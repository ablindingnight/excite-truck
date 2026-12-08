// AI driver (0x8019309C-0x80198F14): the per-car AI behind each computer opponent - tunables
// ("moveout_timer_f", "pass_hys_min", ...), wake/sleep/pit/wreck messages, racing-line following,
// passing and pushing, overheat and turbo management, and the per-frame steering and throttle.
// The AIDriver object is 0x30C bytes. Names are guesses apart from the strings.
#include "game/buildquery.h"
#include "game/common.h"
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
#include "game/deity.h"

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

int IsLoadingActive(void);

extern "C" {
void GamePanic(const char* fmt, ...);  // fatal
void DebugPrint(const char* fmt, ...);  // warning print
f32 PSVECDotProduct(const void* a, const void* b);
f32 PSVECMag(const void* a);
double sqrt(double x);
double fmod(double x, double y);
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);  // random float
int RandomInt(int seed, int n);           // random int
void GetControllerConfigName(void* a);
CarBody* GetRaceCarRec(s32 id);
void fn_80134CD4(s32 car, void* out);
f32* GetLeague(int a);
int GetPhysicsMode(void);
u32 GetPhysicsFlags(void);
f32 GetAiTunable(void* tune, f32 def);
void SetAISpeedFactor(s32 car, f32 v);
s32 GetSkillEntry(s32 car);
int IsOrbitActive(void);
void AttachCarToLines(s32 car);
int IsCarRacing(s32 car);
f32 CalculateFrameTime(void);
void ResetLineFollowerPosition(s32 car);
void SetCarThrottle(void* car, f32 v);
void fn_8018ADAC(void* car, f32 v);
void SetCarBrake(void* car, f32 v);
void fn_8018AE24(void* car, int v);
void RestoreCarDamage(void* car);
void fn_8018A174(void* car);
void* GetGameMode(void);
f32 fn_8013B744(s32 car);
f32 GetOrbitSpeedFactor(s32 car);
int fn_801B89F8(void);
s32 GetRacerCount(void);
s32 GetCarIdByPlace(s32 i);
struct NearCar;
f32 GetPredictedLineX(const NearCar* p);
struct DeityBlob;
DeityBlob* GetDeityCar(s32 id);
s32 GetOrbitSuicide(s32 car);
int FindAIObstacleGap(void* car, V2* out, int a, s32 o);
int GetOrbitPark(s32 car);
}

extern Proxer* gProxerPtr;
extern u32 lbl_8055D430;
extern s32 gPhysicsFrame;
extern f32 gPhysicsTime;
extern f32 __float_epsilon[];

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
} lbl_804349E0;

f32 lbl_8055A488 = 100000.0f;
f32 lbl_8055A48C = -100000.0f;

ModuleTag lbl_8055E530;
UnkStaticFFFF lbl_8055E538;
UnkStaticFFFF lbl_8055E53C;
s32 lbl_8055E540;  // race kind
f32 lbl_8055E544;
f32 gAiPassHysteresisMin;
f32 gAiPassHysteresisMax;
s32 lbl_8055E550;  // live AI drivers
f32 lbl_8055E554;
f32 gAiMinTemperance;
f32 gAiMinHangout;
f32 gAiMaxHangout;
f32 gAiPushoutFactor;
f32 gAiYellowMoveoutFactor;
f32 gAiMoveoutTimerFactor;
f32 gAiPushLatSensitivity;
bool lbl_8055E574;
s32 lbl_8055E578;
f32 lbl_8055E57C;
u8 lbl_8055E580;
f32 gAiMinOverheatTime;
f32 gAiMaxOverheatTime;
AIVec lbl_80434A10;

// Helpers unproven (names and existence): the forms that keep retail's unfolded identities, single constant loads
// and operand order where a plain literal does not.
static inline f32 AiRamp(f32 v, f32 lo, f32 range) { return (v - lo) / range; }
static inline void AiScale(f32* o, const f32* v, f32 k) { o[0] = v[0] * k; o[1] = v[1] * k; o[2] = v[2] * k; }

static inline f32 Clamp01(f32 x) {
    x = 1.0f < x ? 1.0f : x;
    return x > 0.0f ? x : 0.0f;
}

#include "game/idriver.h"

/* Class name unproven */
// A driver that keeps itself in lbl_804349E0: its out-of-line destructor (retail fn_80198DD0) unregisters it, which
// is what makes this unit emit its table (retail lbl_80333390). Init/Start/Stop stay pure (null slots).
class ListedDriver : public IDriver {
public:
    virtual ~ListedDriver(void);
    virtual void v48(void) = 0;  // called on every listed driver (slot 0x48); name unproven
};

extern "C" void GetPairRelativePos(Pair* p, int car, V2* out);
extern "C" void GetProxerPairVelocity(Pair* p, int car, V2* out);

// The drive targets passed to the control sink.
struct AITarget {
    f32 x;      // offset 0x0
    f32 y;      // offset 0x4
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

// One side's best overtaking gap (AIDriver::Avoid left and right; filled by fn_8019703C): the car to pass.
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
    virtual void vf30(void);
    virtual void vf38(const RVec3* dir, RVec3* b, int kind, u8* other);
    virtual void vf3C(const RVec3* pt, RVec3* imp, int a, u8* other);
    virtual void vf44(void);
    // Some code reaches the body through the const accessor, whose read MWCC does not merge with a plain one.
    CarBody* Body(void) const { return body; }
    // The lines blend over 1.5 s when the car changes line.
    struct Followers {
        LineFollower prev;
        LineFollower cur;
        f32 switchTime;
    };
    // The sub-blocks below are the ones vf30 clears one by one.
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
        f32 f50;
        f32 f54;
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
        f32 f104;
        f32 f108;
        f32 f10C;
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
        f32 f134;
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
        f32 f1DC;
        f32 f1E0;
        f32 start;
        f32 f1E8;
        f32 held;
        f32 f1F0;
        f32 bumped;
        f32 f1F8;
        f32 turbo;
        f32 overheat;
        f32 f204;
    };
    struct Wander {
        f32 cur;
        f32 tgt;
        f32 start;
        f32 t0;
        f32 dur;
        f32 next;
        f32 f238;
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
        s32 f4;
        u8 f8;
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
    f32 f20C;              // offset 0x20C
    s32 step;              // offset 0x210
    s32 nextStep;          // offset 0x214
    f32 stepTime;          // offset 0x218
    f32 f21C;              // offset 0x21C
    Wander wander;         // offset 0x220
    Controls ctl;          // offset 0x23C
    f32 steerDamp;         // offset 0x248
    f32 f24C;              // offset 0x24C
    u8 f250;               // offset 0x250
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
    u8 f2A7;               // offset 0x2A7
    f32 hitBrake;          // offset 0x2A8
    char name[8];          // offset 0x2AC
    s32 f2B4;              // offset 0x2B4
    f32 startLane;         // offset 0x2B8
    f32 startBlend;        // offset 0x2BC
    f32 f2C0;              // offset 0x2C0
    s32 rival;             // offset 0x2C4
    LineInfo* line;        // offset 0x2C8
    f32 f2CC;              // offset 0x2CC
    u32 flags;             // offset 0x2D0
    Tuning tuning;         // offset 0x2D4
    Talk talk;             // offset 0x2FC
    u8 pad308[0x30C - 0x308];
};

extern "C" {

int fn_8019309C(AIDriver* d, int car, int v) {
    AIDriver* o = gAiDrivers[car];
    int r = 0;
    if (o && o->connected) {
        r = 1;
        o->talk.car = d->index;
        d->talk.f1 = v;
    }
    return r;
}

int fn_801930DC(AIDriver* d, int car) {
    AIDriver* o = gAiDrivers[car];
    if (o && o->connected) {
        return o->talk.f1;
    }
    return 0;
}

int fn_80193110(AIDriver* d, int car) {
    if (d->talk.car == (u8)car) {
        d->talk.car = 0xFF;
        return 1;
    }
    return 0;
}

void fn_80193138(AIDriver* d, int car) {
    AIDriver* o = gAiDrivers[car];
    if (o) {
        o->talk.f8 = 20;
    }
}

void fn_8019315C(AIDriver* d, int car) {
    AIDriver* o = gAiDrivers[car];
    if (o) {
        o->talk.f4++;
    }
}

int fn_80193184(AIDriver* d, int car) {
    AIDriver* o = gAiDrivers[car];
    if (o) {
        return o->talk.f2;
    }
    return 0;
}

f32 fn_801931AC(f32 t, f32 a, f32 b, f32 len) {
    f32 k = Clamp01(1.0f - t / len);
    return a + k * (b - a);
}

f32 fn_801931EC(f32 t, f32 len) {
    f32 x = 1.0f - t / len;
    f32 lo = gAiMinTemperance;
    x = 1.0f < x ? 1.0f : x;
    return x > lo ? x : lo;
}

static inline f32 Dot4_hm(f32 ax, f32 ay, f32 bx, f32 by) { return ax * bx + ay * by; }  /* Helper name unproven */
// PROVISIONAL: original weighted projection helper name/existence unproven.
static inline void WeightedProjection(V2& result, const V2& side, const V2& direction,
                                      f32 inputX, f32 inputY) {
    result.x = side.x * inputX;
    result.y = side.y * inputX;
    result.x += direction.x * inputY;
    result.y += direction.y * inputY;
}

void TransformPoint2DToWorld(V2* out, const V2* in, const RMtx* m) {
    V2 org;
    V2 side;
    V2 dir;
    V2 r;
    dir.x = m->rot.z.x;
    dir.y = m->rot.z.z;
    f32 len = (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
    len = 0.01f > len ? 0.01f : len;
    f32 inv = 1.0f / len;
    dir.x *= inv;
    dir.y *= inv;
    org.x = m->pos.x;
    org.y = m->pos.z;
    side.x = dir.y;
    side.y = -dir.x;
    f32 inputX = in->x;
    f32 inputY = in->y;
    WeightedProjection(r, side, dir, inputX, inputY);
    r.x += org.x;
    r.y += org.y;
    out->x = r.x;
    out->y = r.y;
}

void TransformPointToLocalXZ(V2* out, const V2* in, const RMtx* m) {
    V2 org;
    V2 side;
    V2 dir;
    V2 rel;
    dir.x = m->rot.z.x;
    dir.y = m->rot.z.z;
    f32 len = (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
    len = 0.01f > len ? 0.01f : len;
    f32 inv = 1.0f / len;
    dir.x *= inv;
    dir.y *= inv;
    org.x = m->pos.x;
    org.y = m->pos.z;
    side.x = dir.y;
    side.y = -dir.x;
    rel.x = in->x - org.x;
    rel.y = in->y - org.y;
    const f32 xValue = Dot4_hm(rel.x, rel.y, side.x, side.y);
    const f32 yValue = Dot4_hm(rel.x, rel.y, dir.x, dir.y);
    out->y = yValue;
    out->x = xValue;
}

void fn_801933FC(AIDriver* d, V2* v) { TransformPointToLocalXZ(v, v, &d->body->world); }

void AIDriver::vf3C(const RVec3* pt, RVec3* imp, int a, u8* other) {
    int isCar = 0;
    if (other && ((RigidBody*)other)->type == 'PCAR') {
        isCar = 1;
    }
    if (isCar) {
        times.bumped = now.time;
        int on = 0;
        if ((lbl_8055D430 & 1) && (lbl_8055D430 & 0x20)) {
            on = 1;
        }
        if (on) {
            f32 m = PSVECDotProduct(pt, pt);
            if (m > 562500.0f) {
                s32 id = ((CarBody*)other)->index;
                s32 cur = rival;
                if (cur == id) {
                    CarBody* rb = GetRaceCarRec(cur);
                    f32 s = 2000.0f + m / 5000.0f;
                    s = s > 5000.0f ? s : 5000.0f;
                    RVec3 v;
                    v.x = 500.0f;
                    v.y = s;
                    v.z = 500.0f;
                    rb->AddImpulse(1.0f, &v, imp);
                    rival = -1;
                } else {
                    rival = id;
                }
            }
        }
    }
}

int fn_80193524(RigidBody* a, RigidBody* b) {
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

void AIDriver::vf44(void) {
    wander.tgt = 0.0f;
    wander.start = 0.0f;
    wander.t0 = gPhysicsTime;
}


void AIDriver::vf38(const RVec3* dir, RVec3* b, int kind, u8* other) {
    if (other) {
        RigidBody* o = (RigidBody*)other;
        if (o->type == 'PCAR') {
            RVec3 rel;
            CarBody* car = body;
            rel.x = o->mtx.pos.x - car->mtx.pos.x;
            rel.y = o->mtx.pos.y - car->mtx.pos.y;
            rel.z = o->mtx.pos.z - car->mtx.pos.z;
            if (PSVECDotProduct(&rel, &body->mtx.rot.z) > 0.0f) {
                f32 s = PSVECDotProduct(&o->vel, &o->mtx.rot.z);
                if (s > 4.4444447f) {
                    if ((f32)__fabs(PSVECDotProduct(&o->vel, &o->mtx.rot.x) / s) > 0.176f) {
                        hitBrake += 0.1f;
                    }
                }
            }
        }
        u32 t = o->type;
        if ((t == 'ACAR' || t == 'PCAR') && fn_80193524(body, o)) {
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
            if (v < 22.222223f) {
                if (kind != 0x6D || v < 2.2222223f) {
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

void fn_80193CE0(AIDriver* d);
void TryPitAiCar(AIDriver* d, const char* why);

void AiDriverWake(AIDriver* d) { fn_80193CE0(d); }

inline void fn_80193870(AIDriver* d) { TryPitAiCar(d, "console"); }

void ApplyAiWreckImpulse(AIDriver* d);

// AI debug console commands: name and handler (stored as a pointer to member: this delta, vtable slot).
struct AICommand {
    const char* name;
    s32 thisDelta;
    s32 vtblSlot;
    void (*fn)(AIDriver* d);
};

void AiDriverSleep(AIDriver* d);

AICommand gAICommands[4] = {
    {"wake", 0, -1, AiDriverWake},
    {"sleep", 0, -1, AiDriverSleep},
    {"pit", 0, -1, fn_80193870},
    {"wreck", 0, -1, ApplyAiWreckImpulse},
};

void ApplyAiWreckImpulse(AIDriver* d) {
    RVec3 pos;
    RVec3 at;
    RVec3 imp;
    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = 13349.999f;
    CarBody* car = d->body;
    imp.x = 10.0f;
    imp.y = 0.0f;
    imp.z = 0.0f;
    at.x = car->world.pos.x + imp.x;
    at.y = car->world.pos.y + imp.y;
    at.z = car->world.pos.z + imp.z;
    d->body->AddImpulse(1.0f, &pos, &at);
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

void fn_801942F0(AIDriver* d, int on);
void fn_8019416C(AIDriver* d, const char* why);

void AIDriver::Connect(void) {
    if (connected) {
        DebugPrint("AIDriver::Connect(): Car %d: already connected!", index);
        return;
    }
    connected = 1;
    f24C = body->f5B0;
    fn_801942F0(this, 1);
    AIDriver::vf30();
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
    lbl_8055E550--;
}

void AIDriver::Init(void* carp, void* q) {
    CarBody* car = (CarBody*)carp;
    body = car;
    nextStep = 2;
    connected = 0;
    index = car->index;
    fn_80134CD4(index, name);
    wheels = body->wheels;
    gAiDrivers[index] = this;
    DeityBlob* x = body->src;
    deity = x;
    ideal = x->Ideal();
    if (lbl_8055E550++ == 0) {
        lbl_8055A488 = GetLeague(-1)[0];
        lbl_8055A48C = GetLeague(-1)[1];
        lbl_8055E580 = 1;
        lbl_8055E540 = fn_801769CC()->type != 0x180304;
        lbl_8055E554 = ideal->line->len[0];
        gAiMoveoutTimerFactor = GetAiTunable((void*)"moveout_timer_f", 1.0f);
        gAiYellowMoveoutFactor = GetAiTunable((void*)"yellow_moveout_f", 1.0f);
        gAiPushoutFactor = GetAiTunable((void*)"pushout_factor", 1.0f);
        gAiMinTemperance = GetAiTunable((void*)"min_temperance", 0.5f);
        GetAiTunable((void*)"moveout_factor", 1.0f);
        lbl_8055E544 = 1.0f;
        gAiPassHysteresisMin = GetAiTunable((void*)"pass_hys_min", 5.0f);
        gAiPassHysteresisMax = GetAiTunable((void*)"pass_hys_max", 13.0f);
        gAiMinHangout = GetAiTunable((void*)"min_hangout", 0.993f);
        gAiMaxHangout = GetAiTunable((void*)"max_hangout", 0.999f);
        gAiPushLatSensitivity = GetAiTunable((void*)"push_lat_sens", 1.1f);
        gAiMinOverheatTime = GetAiTunable((void*)"min_overheat_t", 60.0f);
        gAiMaxOverheatTime = GetAiTunable((void*)"max_overheat_t", 240.0f);
        lbl_8055E578 = 0;
    }
    AIDriver::vf30();
}

void AiDriverSleep(AIDriver* d) { d->asleep = 1; }

void fn_80193CE0(AIDriver* d) {
    d->vf30();
    d->asleep = 0;
}

f32 fn_80193D20(void) { return GetRandomFloatInRange(3, gAiMinOverheatTime, gAiMaxOverheatTime); }

void UpdateAiLinePosition(AIDriver* d, f32 t);

void AIDriver::vf30(void) {
    f32 t = gPhysicsTime;
    lbl_8055E57C = 0.0f;
    lbl_8055E574 = GetPhysicsMode() == 2;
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
    f2C0 = 0.0f;
    pitLine = 0.0f;
    flags = 0;
    f2A7 = 0;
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
    times.f1F8 = -1000.0f;
    times.turbo = -1000.0f;
    times.f204 = -1000.0f;
    times.overheat = fn_80193D20();
    f20C = 0.0f;
    u8 on = 0;
    if ((GetPhysicsFlags() & 0x800) && body->f1F0 != 0x50) {
        on = 1;
    }
    asleep = on;
    wasAirborne = 0;
    memset(&now, 0, sizeof(now));
    DeityBlob* p = deity;
    now.state = p->State();
    CarBody* car = body;
    f32 fullControl = 1.0f;
    f32 defaultSpeed = 4.4444447f;
    f32 clearControl = 0.0f;
    pitBlend = clearControl;
    pass.nudge = clearControl;
    pass.lastNudge = clearControl;
    pass.nudgeDecay = fullControl;
    pass.nudgeTime = clearControl;
    pass.hold = 0;
    lineSpeed = defaultSpeed;
    startBlend = 6.0f;
    u8* x = (u8*)car->block.w4C;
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
        f250 = 0;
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
    if (body->f1F0 == 0x50) {
        AttachCarToLines(index);
        int take = 0;
        if (!IsCarRacing(index)) {
            f32 l = gPhysicsTime;
            if (CalculateFrameTime() < l) {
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
    UpdateAiLinePosition(this, t);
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
    tuning.start = t;
    tick = index * 4;
}

void fn_8019416C(AIDriver* d, const char* why) {}

void SetAiThrottle(AIDriver* d, f32 v) {
    d->ctl.throttle = Clamp01(v);
    SetCarThrottle(d->body, d->ctl.throttle);
}

static inline s32 SignBit(f32 x) { return *(s32*)&x & 0x80000000; }
static inline f32 ClampS(f32 x, f32 lo, f32 hi) {
    x = hi < x ? hi : x;
    return x > lo ? x : lo;
}
void ApplySmoothedAiSteering(AIDriver* d, f32 v) {
    f32 dv = ClampS(v - d->ctl.steer, -0.2f, 0.2f);
    d->ctl.steer += dv;
    if (d->steerDamp < 2.0f && SignBit(d->body->f25F0) != SignBit(d->ctl.steer)) {
        d->steerDamp += 0.1f;
    }
    f32 g = Clamp01(d->steerDamp);
    d->ctl.steer = d->ctl.steer * (1.0f - g);
    d->ctl.steer = ClampS(d->ctl.steer, -1.0f, 1.0f);
    fn_8018ADAC(d->body, d->ctl.steer);
}

void SetAiBrakeInput(AIDriver* d, f32 v) {
    d->ctl.brake = Clamp01(v);
    SetCarBrake(d->body, d->ctl.brake);
}

void fn_801942F0(AIDriver* d, int on) {
    if ((d->flags & 0x20) || on) {
        d->body->f267C = 1;
    } else {
        d->body->f267C = 0;
    }
}

// PROVISIONAL: named negative coordinate owns the real unary result; original scope unproven.
static inline f32 Cross2(f32 ax, f32 ay, f32 bx, f32 by) { f32 negativeX=-ax; return ay*bx + negativeX*by; }

// PROVISIONAL: real previous/current geometry inputs and borrowed previous Y; original API unproven.
// PROVISIONAL: original previous-projection borrow/local scope unproven.
static inline f32 PreviousRecoveryProjection(f32 ax, f32 ay, f32 bx, const f32& by) {
    f32 previousOffsetY = by;
    f32 negativeX = -ax;
    return ay*bx + negativeX*previousOffsetY;
}
// PROVISIONAL: original actual-follower field accessor/name/ownership unproven.
static inline f32 CurrentRecoveryDirectionX(const LineFollower& follower) {
    return follower.dir.x;
}

// PROVISIONAL: original two-result blend ownership/names unproven.
static inline f32 RecoveryCrossBlend(f32 px, const f32& py, f32 cy, const f32& qx, const f32& qy, f32 dx, f32 negativeX, f32 dy, f32 t) {
    f32 currentCross = cy*dx + negativeX*dy;
    f32 previousCross = PreviousRecoveryProjection(px,py,qx,qy);
    return Lerp(previousCross, currentCross, t);
}
void fn_80194324(AIDriver* d) {
    if (IsLoadingActive()) {
        d->flags |= 0x10;
    }
    int ok = 1;
    f32 lim = 60.0f;
    f32 lo = 8.0f;
    if (!(d->flags & 0x10)) {
        ok = d->body->speed > 6.6666665f;
        if (ok) {
            f32 dt = d->now.time - d->lines.switchTime;
            f32 v;
            int blend = dt < 1.5f;
            if (blend) {
                f32 fraction = dt / 1.5f;
                v = RecoveryCrossBlend(d->lines.prev.dir.x, d->lines.prev.dir.y, d->lines.cur.dir.y, d->lines.prev.off.x, d->lines.prev.off.y, d->lines.cur.off.x, -CurrentRecoveryDirectionX(d->lines.cur), d->lines.cur.off.y, fraction);
            } else {
                // PROVISIONAL: original current right-Y input ownership unproven.
                f32 currentRightY = d->lines.cur.off.y;
                v = Cross2(d->lines.cur.dir.x, d->lines.cur.dir.y, d->lines.cur.off.x, currentRightY);
            }
            ok = (f32)__fabs(v) < lim;
        }
        if (!ok && d->times.lost >= lo) {
            void* w = GetGameMode();
            ((VMode*)w)->vAC(d->index);
            d->times.lost = 0.0f;
        }
    }
    if (!ok) {
        d->times.lost += 4.2375712f;
    } else {
        f32 v = d->times.lost - 4.2375712f;
        d->times.lost = v > 0.0f ? v : 0.0f;
    }
}

void TryPitAiCar(AIDriver* d, const char* why);
void AiDriverSleep(AIDriver* d);

void UpdateAiDisabledState(AIDriver* d) {
    DState* s = d->now.state;
    u8 w = s->hold;
    d->held = w;
    if (w) {
        if (d->times.held < 0.0f) {
            d->times.held = d->now.time;
        }
        switch (lbl_8055E540) {
        case 2:
            RestoreCarDamage(d->body);
            break;
        case 1:
            if (!(d->flags & 0x200)) {
                TryPitAiCar(d, "disabled");
            }
            break;
        case 0:
            AiDriverSleep(d);
            break;
        }
        DeityBlob* p = d->deity;
        VI(p)->v30(-1);
    } else {
        d->times.held = -1.0f;
    }
}


void fn_80194590(AIDriver* d) {
    if (d->pitStep == 0) {
        s32 k = 1;
        d->pitStep = 1;
        if (d->turn == 1) {
            k = -1;
        }
        d->pitLine = (f32)k * (d->now.trackHalf + lbl_8055A488 / 2.0f);
    }
}

void TryPitAiCar(AIDriver* d, const char* why) {
    if (d->body->f1F0 == 0x50) {
        if (d->now.state->mode == 3) {
            fn_80194590(d);
        }
    } else {
        fn_80194590(d);
    }
}

static inline f32 Blend(AIDriver* d, AITune* a, AITune* b, int o) {
    return LerpClamped(F32(a, o), F32(b, o), (d->now.time - d->tuning.start) / b->onT);
}

void UpdateAIExceptionBlend(AIDriver* d) {
    AITune* e = d->line->exc.Find(d->now.travel);
    if (e != d->tuning.to) {
        d->tuning.from = d->tuning.to;
        d->tuning.to = e;
        d->tuning.start = d->now.time;
    }
    d->tuning.cur.passout = Blend(d, d->tuning.from, d->tuning.to, 0x8);
    d->tuning.cur.moveout = Blend(d, d->tuning.from, d->tuning.to, 0x4);
    d->tuning.cur.pushSens = Blend(d, d->tuning.from, d->tuning.to, 0xC);
    d->tuning.cur.lookahead = Blend(d, d->tuning.from, d->tuning.to, 0x10);
    d->tuning.cur.checks = Blend(d, d->tuning.from, d->tuning.to, 0x14);
}

void UpdateAiDriverFlag(AIDriver* d);
void fn_80195F6C(AIDriver* d);

void fn_80194844(AIDriver* d) {
    UpdateAiDriverFlag(d);
    d->f250 = 0;
    d->now.speed = d->body->speed;
    d->now.time = gPhysicsTime;
    fn_80195F6C(d);
    UpdateAIExceptionBlend(d);
    d->aim.valid = 0;
    d->aim.offset = 0.0f;
}


f32 GetOrbitSideOffset(int i, f32* wander);

// Target lateral offset: the lane blend (plus the wander), scaled by the throttle response, pushed back when
// the car is over the lane edge and finally clamped to the track width.
static inline void LaneLimits(f32* limits, f32 width, f32 position) {
    limits[1] = width-position;
    limits[0] = -width-position;
}

static inline f32 AbsF(f32 v) { double a = __fabs(v); return a; }

f32 GetAiSideOffset(AIDriver* d, f32 t, int steer) {
    f32 wander;
    f32 out = 0.0f;
    d->wander.cur = LerpClamped(d->wander.start, d->wander.tgt, (d->now.time - d->wander.t0) / d->wander.dur);
    f32 k = GetOrbitSideOffset(d->index, &wander);
    d->wander.cur = d->wander.cur + k * (wander - d->wander.cur);
    f32 slow = lbl_8055E544 * (5.0f * lbl_8055A488 * d->tuning.cur.moveout);
    f32 fast = 1.5f * lbl_8055A488 * gAiYellowMoveoutFactor;
    f32 resp = fn_801931EC(t, d->f2CC);
    int calm = d->mode == 0 || d->mode == 3;
    f32 gain = calm ? resp * slow : resp * fast;
    f32 push = 0.0f;
    if (steer && d->aim.valid) {
        f32 x = d->aim.offset;
        f32 over = gain / 2.0f + AbsF(x) - d->now.laneHalf;
        over = over > 0.0f ? over : 0.0f;
        f32 sign = x > 0.0f ? 1.0f : -1.0f;
        push = -sign * over;
    }
    f32 bias = d->pass.nudge;
    f32 lim[2] = {0};
    out += push + d->wander.cur * gain;
    out += bias * d->tuning.cur.passout;
    if (steer) {
        if ((f32)__fabs(d->now.lateral) < 2.0f + d->now.trackHalf) {
            LaneLimits(lim, d->now.laneHalf, d->aim.offset);
            f32 r = lim[1] < out ? lim[1] : out;
            out = r > lim[0] ? r : lim[0];
        } else {
            out = 0.0f;
        }
    }
    d->wander.f238 = out;
    return d->wander.f238;
}

static inline V2 LerpXY(const RVec3* a, const RVec3* b, f32 t) {
    V2 r;
    f32 dy = b->y - a->y;
    f32 dx = b->x - a->x;
    r.y = a->y + t * dy;
    r.x = a->x + t * dx;
    return r;
}

void LerpRVec3(AIDriver* d, RVec3* out, RVec3* a, RVec3* b, f32 t) {
    V2 c = LerpXY(a, b, t);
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
f32 fn_801B3064(void);
f32 GetAiCarHalfLength(void);
f32 PSVECDistance(const void* a, const void* b);
class LineFollower;
void SampleIdealLineAhead(LineFollower* f, f32 dist, V2* outPos, V2* outDir, f32* outSpeed, ILPos* outIl);

void ComputeAiTargetLine(AIDriver* d, AITarget* out, f32 t);
f32 fn_80194F70(const RVec3* n, const RVec3* a, const RVec3* b);
}

// Fills the drive targets: steering point, then the target speed (start ramp, following the leader of the
// group or drafting the first free car), a per-car wobble, and finally hands it all to the control sink.


// The speed bonus toward another car: n . (a - b). A template (name unproven): retail emits it right after
// fn_80194C4C and BEFORE the DeityBlob::v2C copy that function queues; a plain or inline function comes after the copy.
template <class V>
f32 DotDiff(const V* n, const V* a, const V* b) {
    V v;
    v.x = a->x - b->x;
    v.y = a->y - b->y;
    v.z = a->z - b->z;
    return PSVECDotProduct(n, &v);
}

void fn_80194C4C(AIDriver* d, AITarget* out, f32 t) {
    ComputeAiTargetLine(d, out, t);
    DState* g = d->now.state;
    f32 w = g->grid.lane;
    out->x = out->x + d->drive.lineSide.x * w;
    out->y = out->y + d->drive.lineSide.y * w;
    f32 speed = GetAiPitSpeed();
    if (GetPhysicsFlags() & 0x400) {
        f32 now = gPhysicsTime;
        f32 k = Clamp01(InvLerp(0.0f, 7.0f, now - fn_801B3064()));
        speed = Lerp(0.0f, speed, k);
    }
    if (g->grid.ahead == 0) {
        out->speed = speed;
        for (int i = 0; i < GetRacerCount(); i++) {
            CarBody* me;
            DeityBlob* r = GetDeityCarByIndex(i);
            if (i == d->index) {
                continue;
            }
            if (r->State()->grid.ahead == 0) {
                me = d->body;
                RigidBody* other = (RigidBody*)r->Car();
                out->speed = out->speed + DotDiff(&d->body->mtx.rot.z, &other->mtx.pos, &me->mtx.pos);
                break;
            }
        }
    } else {
        f32 gap = 0.61f + (lbl_8055A48C + GetAiCarHalfLength());
        f32 dist = PSVECDistance(&((RigidBody*)g->grid.ahead)->mtx.pos, &d->body->mtx.pos);
        if (dist > gap) {
            f32 k = Clamp01((dist - gap) / (2.0f * gap - gap));
            out->speed = speed + k * ((4.4444447f + speed) - speed);
        } else {
            f32 lo = speed - 4.4444447f;
            lo = 0.0f > lo ? 0.0f : lo;
            f32 k = Clamp01((dist - (0.61f + lbl_8055A48C)) / (gap - (0.61f + lbl_8055A48C)));
            out->speed = lo + k * (speed - lo);
        }
    }
    out->speed = out->speed + PingPongSmoothStep(-0.8888889f, 0.8888889f, 5.0f, d->now.time + 1.72f * d->index);
    out->k = 0.7f;
    if (d->body->link == 0) {
        out->speed = 0.0f;
        d->flags |= 0x10;
    }
    d->deity->v2C(out, &out->speed, (s32*)&d->flags);
    d->flags |= 0x826;
}


f32 fn_80194FC8(AIDriver* d) { return fn_8013B744(d->index); }

}  // extern "C"

extern u32 lbl_8055D430;  // debug flags
f32 fn_801931AC(f32 t, f32 a, f32 b, f32 len);
f32 GetAiSideOffset(AIDriver* d, f32 t, int steer);
f32 fn_80194FC8(AIDriver* d);
CarBody* GetRaceCarRec(s32 car);
extern "C" void GetPairRelativePos(Pair* p, int car, V2* out);

static inline V2 LerpV2(const V2& a, const V2& b, f32 t) {
    V2 r;
    r.x = Lerp(a.x, b.x, t);
    f32 fromY = a.y;
    r.y = Lerp(fromY, b.y, t);
    return r;
}

// Where the AI's line is `ahead` metres on: while it is switching lines (old 0x168, new 0x19C) the two
// are blended over the switch length.
static inline void LineAhead(AIDriver* d, f32 ahead, V2* pos, f32* speed, f32* height) {
    f32 at = d->now.time;
    int blend = at - d->lines.switchTime < 1.5f;
    if (blend) {
        ILPos a;
        ILPos b;
        V2 pa;
        V2 pb;
        V2 da;
        V2 db;
        f32 sa;
        f32 sb;
        SampleIdealLineAhead(&d->lines.prev, ahead, &pa, &da, &sa, &a);
        SampleIdealLineAhead(&d->lines.cur, ahead, &pb, &db, &sb, &b);
        if (speed) {
            *speed = sa + ((at - d->lines.switchTime) / 1.5f) * (sb - sa);
        }
        if (pos) {
            *pos = LerpV2(pa, pb, (at - d->lines.switchTime) / 1.5f);
        }
        if (height) {
            f32 ha = Lerp(a.seg->height, a.seg->next->height, a.t);
            f32 hb = Lerp(b.seg->height, b.seg->next->height, b.t);
            *height = ha + ((at - d->lines.switchTime) / 1.5f) * (hb - ha);
        }
    } else if (height) {
        ILPos b;
        SampleIdealLineAhead(&d->lines.cur, ahead, pos, 0, speed, &b);
        *height = Lerp(b.seg->height, b.seg->next->height, b.t);
    } else {
        SampleIdealLineAhead(&d->lines.cur, ahead, pos, 0, speed, 0);
    }
}

static inline f32 Clamp01F(f32 v) {
    f32 t = 1.0f < v ? 1.0f : v;
    return t > 0.0f ? t : 0.0f;
}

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

static inline f32 InitialLineCurvature(AIDriver* d, LineInfo* prm) {
    ILPos point;
    SampleIdealLineAhead(d->ideal, prm->params.curvDist + prm->params.curvT * d->now.speed, 0, 0, 0, &point);
    return Lerp(point.seg->unk24, NextPositionCurvature(&point), point.t);
}
// PROVISIONAL: real readonly follower-resource query of its fourth span value.
static inline f32 FollowerResourceSpan3(const LineFollower* follower) {
    return follower->line->len[3];
}

// PROVISIONAL: target-speed output and clamped first lookahead distance.
static inline f32 InitialTargetDistance(AIDriver* d, AITarget* out) {
    LineInfo* prm = d->line;
    f32 curvature = InitialLineCurvature(d, prm);
    out->k = d->tuning.cur.lookahead * fn_801931AC(curvature, prm->params.minT,
                                                 prm->params.maxT, FollowerResourceSpan3(d->ideal));
    f32 ahead = out->k * d->now.speed;
    ahead = d->line->params.minDist > ahead ? d->line->params.minDist : ahead;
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

// PROVISIONAL local call-site boundary; other callers retain existing helper.
// PROVISIONAL: complete sampled position owns its real time normalization.
// Existing AiRamp and per-component Lerp preserve the ordered F32 operations.
// Original helper name and boundary are unproven; external ABI is unchanged.
static inline V2 SampledTransitionPosition(const V2& a, const V2& b, f32 at, f32 start) {
    return V2C(Lerp(a.x, b.x, AiRamp(at, start, 1.5f)),
               Lerp(a.y, b.y, AiRamp(at, start, 1.5f)));
}

// PROVISIONAL: complete interpolation borrows its actual current speed sample.
// Both uses read the same query-produced slot before the final output store.
// Original helper name and scalar input ownership remain unproven.
static inline f32 InterpolateSampledSpeed(const f32& current, f32 next, f32 fraction) {
    return current + fraction * (next - current);
}

// PROVISIONAL: two real line samples and their actual conditional speed result.
static inline void QueryTransitionTargets(AIDriver* d, f32 ahead, f32 at,
                                       V2* pa, V2* da, ILPos* a,
                                       V2* pb, V2* db, ILPos* b, f32* speed, V2* pos) {
    f32 speedValues[2];
    SampleIdealLineAhead(&d->lines.prev, ahead, pa, da, &speedValues[0], a);
    SampleIdealLineAhead(&d->lines.cur, ahead, pb, db, &speedValues[1], b);
    if (speed) {
        *speed = InterpolateSampledSpeed(speedValues[0], speedValues[1], AiRamp(at, d->lines.switchTime, 1.5f));
    }
    if (pos) {
        *pos = SampledTransitionPosition(*pa, *pb, at, d->lines.switchTime);
    }
}

static inline void TargetLineAhead(AIDriver* d, f32 ahead, V2* pos, f32* speed, f32* height) {
    f32 at = d->now.time;
    int blend = at - d->lines.switchTime < 1.5f;
    if (blend) {
        ILPos a;
        ILPos b;
        V2 pa;
        V2 pb;
        V2 da;
        V2 db;
        QueryTransitionTargets(d, ahead, at, &pa, &da, &a, &pb, &db, &b, speed, pos);
        if (height) {
            // Same complete new-sample/old-sample blend as exact fn_80195654.
            // Original helper boundaries and local names remain unproven.
            f32 k = AiRamp(at, d->lines.switchTime, 1.5f);
            IdealPoint* newPoint = b.seg;
            IdealPoint* oldPoint = a.seg;
            IdealPoint* newNext = newPoint->next;
            f32 newHeight = Lerp(newPoint->height, newNext->height, b.t);
            f32 oldHeight = Lerp(oldPoint->height, NextPositionHeight(&a), a.t);
            *height = Lerp(oldHeight, newHeight, k);
        }
    } else if (height) {
        QueryLineHeight(&d->lines.cur, ahead, pos, speed, height);
    } else {
        SampleIdealLineAhead(&d->lines.cur, ahead, pos, 0, speed, 0);
    }
}
// PROVISIONAL: complete real relative-position query and used forward value.
static inline f32 RelativeForwardDistance(Pair* pair, int car) {
    V2 rel;
    GetPairRelativePos(pair, car, &rel);
    return rel.y;
}

// PROVISIONAL: complete real debug chase-target update.
static inline void ChaseLineTargets(AIDriver* d, AITarget* out) {
    s32 lead = d->rival;
    if (lead != -1) {
        Pair* pr = gProxerPtr->Rec(d->index)->table[lead];
        if (pr->dist2 < 2500.0f) {
            CarBody* car = GetRaceCarRec(lead);
            f32 forward = RelativeForwardDistance(pr, d->index);
            if (forward > 0.0f) {
                out->x = car->mtx.pos.x;
                out->y = car->mtx.pos.z;
                f32 v = car->f25CC;
                out->speed = 22.222223f + v;
            } else {
                f32 v = car->f25CC - 4.4444447f;
                out->speed = v > 4.4444447f ? v : 4.4444447f;
            }
        }
    }
}

void ComputeAiTargetLine(AIDriver* d, AITarget* out, f32 t) {
    f32 ahead = InitialTargetDistance(d, out);
    TargetLineAhead(d, ahead, (V2*)out, &out->speed, &d->aim.offset);
    d->aim.pos.x = out->x;
    d->aim.pos.y = out->y;
    d->aim.valid = 1;
    TargetLineAhead(d, 0.65f * ahead, 0, &out->speed, 0);
    out->speed = out->speed * fn_80194FC8(d);
    if (d->held) {
        f32 k = Clamp01F(InvLerp(d->times.held, d->times.held + 10.0f, d->now.time));
        out->speed = out->speed * Lerp(1.0f, 0.8f, Lerp(0.0f, 1.0f, k));
    }
    f32 side = GetAiSideOffset(d, t, 0);
    out->x += d->drive.lineSide.x * side;
    out->y = out->y + d->drive.lineSide.y * side;
    if (d->mode == 3) {
        f32 k = Clamp01F(InvLerp(d->times.f1DC, d->times.f1DC + 12.0f, d->now.time));
        out->speed = out->speed * Lerp(1.0f, 0.7f, k);
    }
    int chase = (lbl_8055D430 & 1) && (lbl_8055D430 & 0x20);
    if (chase) {
        ChaseLineTargets(d, out);
    }
    d->deity->v28(out, &out->speed, (s32*)&d->flags);
}

void ComputeAiOffsetTargetLine(AIDriver* d, AITarget* out, f32 t) {
    ComputeAiTargetLine(d, out, t);
    f32 k = d->startLane;
    out->x = out->x + d->drive.lineSide.x * k;
    out->y = out->y + d->drive.lineSide.y * k;
}

void fn_801971AC(AIDriver* d, V2* io);
void fn_801981A0(AIDriver* d, AITarget* out);
void fn_8019743C(AIDriver* d, AITarget* out);
void SteerAroundFollowedCar(AIDriver* d, AITarget* out);
void SteerAIAroundObstacles(AIDriver* d, V2* io);

// A 2D point copied as words (array member; precip's PVec2 has float fields, so this one has its own name).
struct WordVec2 {
    f32 v[2];
};

struct Pos4 {
    WordVec2 p;
    f32 c;
    f32 d;
};

void fn_80195654(AIDriver* d, AITarget* out) {
    d->flags = 0;
    f32 dt = d->now.time - d->lines.switchTime;
    f32 t;
    bool blend = dt < 1.5f;
    if (blend) {
        f32 k = dt / 1.5f;
        IdealPoint* a = d->lines.cur.il.seg;
        IdealPoint* b = d->lines.prev.il.seg;
        IdealPoint* an = a->next;
        IdealPoint* bn = b->next;
        f32 va = Lerp(a->unk24, an->unk24, d->lines.cur.il.t);
        f32 vb = Lerp(b->unk24, bn->unk24, d->lines.prev.il.t);
        t = Lerp(vb, va, k);
    } else {
        IdealPoint* a = d->lines.cur.il.seg;
        t = Lerp(a->unk24, a->next->unk24, d->lines.cur.il.t);
    }
    if (d->mode == 1) {
        fn_80194C4C(d, out, t);
    } else {
        ComputeAiTargetLine(d, out, t);
        if (d->now.time - d->times.start < d->startBlend) {
            Pos4 tmp;
            tmp.p = *(WordVec2*)out;
            tmp.c = out->speed;
            tmp.d = out->k;
            ComputeAiOffsetTargetLine(d, (AITarget*)&tmp, t);
            f32 k = (d->now.time - d->times.start) / d->startBlend;
            LerpRVec3(d, (RVec3*)out, (RVec3*)&tmp, (RVec3*)out, k * k);
        }
    }
    fn_801971AC(d, (V2*)out);
    d->lineSpeed = out->speed;
    fn_801981A0(d, out);
    fn_8019743C(d, out);
    SteerAroundFollowedCar(d, out);
    SteerAIAroundObstacles(d, (V2*)out);
    if (GetOrbitPark(d->index)) {
        d->flags |= 0x50;
    }
}

void fn_80195830(AIDriver* d) {
    fn_80195654(d, &d->drive.target);
    fn_801933FC(d, (V2*)&d->drive.target);
    f32 x = d->drive.target.x;
    f32 y = d->drive.target.y;
    d->drive.dir.x = x;
    d->drive.dir.y = y;
    f32 l = (f32)sqrt(x * x + y * y);
    l = 0.01f > l ? 0.01f : l;
    f32 inv = 1.0f / l;
    d->drive.dir.x = d->drive.dir.x * inv;
    d->drive.dir.y = d->drive.dir.y * inv;
}

void fn_801958C4(AIDriver* d) { d->steerDamp *= 0.9409f; }

void UpdateAiDriverFlag(AIDriver* d) {
    DState* s = d->now.state;
    s32 old = d->mode;
    s32 n = s->mode;
    if (old == n) {
        return;
    }
    switch (n) {
    case 0:
        d->times.start = d->now.time;
        d->startLane = s->grid.lane;
        d->pitStep = 0;
        break;
    case 1:
        d->times.f1E8 = -1000.0f;
        break;
    case 3:
    {
        f32 v = d->now.lateral;
        d->times.f1DC = d->now.time;
        d->f2C0 = v > 0.0f ? 1.0f : -1.0f;
    }
        break;
    default:
        GamePanic("AIDriver: Unrecognized flag %d", old);
        break;
    }
    d->mode = n;
}

void PickAiSideOffset(AIDriver* d, f32 v);
void fn_801961F8(AIDriver* d, const char* why);

void fn_801959AC(AIDriver* d) {
    if (d->f2A7 && d->body->airborne > 0) {
        d->f2A7 = 0;
        fn_8018A174(d->body);
    }
    if (!((f32)__fabs(d->body->f2690) <= __float_epsilon[0])) {
        fn_801961F8(d, "i am damaged");
    }
    PickAiSideOffset(d, 0.0f);
    fn_801942F0(d, d->now.time - d->times.bumped > 1.0f);
    switch (d->pitStep) {
    case 1:
    {
        f32 off = d->pitLine;
        if ((f32)__fabs(d->now.lateral - off) < 0.61f) {
            d->pitStep = 2;
        }
        break;
    }
    case 2:
        if (d->now.speed < 0.44444445f) {
            AiDriverSleep(d);
        }
        break;
    }
    if ((f32)__fabs(d->now.lateral) > 1.0f + d->now.trackHalf && !(d->flags & 8)) {
        fn_8019416C(d, "offroad");
    }
    int z = d->body->airborne == 0;
    if (z && !d->wasAirborne) {
        d->times.f204 = d->now.time;
    }
    d->wasAirborne = z;
}


void PickAiSideOffset(AIDriver* d, f32 v) {
    static f32 lbl_80333308[9] = {5.0f, 15.0f, 4.0f, 1.0f, 1.5f, 0.9f, 0.3f, 0.8f, 0.4f};
    if (!(d->wander.next < d->now.time) && v == 0.0f) {
        return;
    }
    bool on = fn_801769CC()->type != 0x180201;
    if (on) {
        int one = d->mode == 1;
        f32* tbl;
        if (one) {
            tbl = lbl_80333308 + 3;
        } else {
            tbl = lbl_80333308;
        }
        d->wander.t0 = d->now.time;
        d->wander.next = GetRandomFloatInRange(3, tbl[0], tbl[1]);
        if (!one) {
            d->wander.next *= gAiMoveoutTimerFactor;
        }
        f32 current = d->wander.cur;
        f32 next = d->wander.next;
        f32 now = d->now.time;
        next += now;
        d->wander.start = current;
        d->wander.next = next;
        d->wander.dur = tbl[2];
        if (one) {
            d->wander.tgt = GetRandomFloatInRange(3, -0.5f, 0.5f);
        } else {
            d->wander.tgt = GetRandomFloatInRange(3, -1.0f, 1.0f);
        }
        if (v != 0.0f) {
            d->wander.tgt = (v > 0.0f ? 1.0f : -1.0f) * AbsF(d->wander.tgt);
        }
    } else {
        f32 t = d->now.time;
        f32 z = 0.0f;
        d->wander.next = t;
        d->wander.start = z;
        d->wander.tgt = z;
        d->wander.t0 = t;
        d->wander.dur = t;
    }
}

void UpdateAiStuckState(AIDriver* d) {
    if (!(d->tick & 0x7F)) {
        fn_80194324(d);
        UpdateAiDisabledState(d);
    }
    if (d->now.speed < 6.6666665f && d->stuck > 100.0f) {
        d->stuck = -200.0f;
        if (d->pitStep == 0) {
            s32 m = d->step;
            if (m != 1) {
                if (d->nextStep == 2) {
                    d->nextStep = m;
                    d->step = 1;
                } else {
                    d->step = 1;
                }
                d->stepTime = d->now.time;
            }
        } else {
            d->pitStep = 2;
        }
    } else {
        d->stuck *= 0.984064f;
    }
    d->tick++;
}

}  // extern "C"

extern "C" {
u32 fn_801388F4(IdealPoint* a);

// Tracks the car's race-line position; re-aims the line follower at most every 1.5 s.
// True when the driver had a line segment and the car has moved onto a different one.
static inline bool SegChanged(AIDriver* d, CenterLine* seg) { return d->lines.cur.line && d->lines.cur.line != seg; }

void UpdateAiLinePosition(AIDriver* d, f32 t) {
    LineFollower* pos = d->deity->Line();
    d->f2CC = pos->line->len[3];
    d->line = (LineInfo*)pos->line->blips;
    d->turn = fn_801388F4(pos->il.seg);
    CarBody* car = d->body;
    bool changed = SegChanged(d, pos->line);
    if (changed) {
        d->lines.prev = d->lines.cur;
        d->lines.switchTime = gPhysicsTime;
    }
    d->lines.cur = *pos;
    bool recent = t - d->lines.switchTime < 1.5f;
    if (recent) {
        f32 s = car->f5BC;
        RVec3 p;
        p.x = car->world.pos.x + car->mtx.rot.z.x * s;
        p.y = car->world.pos.y + car->mtx.rot.z.y * s;
        p.z = car->world.pos.z + car->mtx.rot.z.z * s;
        V2 q;
        q.x = p.x;
        q.y = p.z;
        d->lines.prev.Update(&q);
    }
}


// Re-anchors the AI on the ideal line: lane half-width and margin, track limits, the look-ahead point and
// the line direction there.
// Squared length (name unproven): retail evaluates the squares inside an inline, which is what orders them
// against the caller's other float work.
static inline f32 MagSq(const V2& v) { return v.x * v.x + v.y * v.y; }

void fn_80195F6C(AIDriver* d) {
    if (d->asleep) {
        return;
    }
    ILPos prev = d->ideal->il;
    UpdateAiLinePosition(d, d->now.time);
    d->ideal->il.mode = 0;
    f32 w = d->ideal->il.seg->width;
    if (!(prev.seg->section & 1)) {
        w *= 100.0f;
    }
    d->now.trackHalf = 0.5f * w;
    d->now.laneHalf = 0.5f * (w - lbl_8055A488) - 0.305f;
    int calm = d->mode == 0 || d->mode == 3;
    if (!calm) {
        d->now.laneHalf = d->now.laneHalf - 0.61f;
    }
    if (d->now.laneHalf <= 0.0f) {
        DebugPrint("%.1f == (%.1f-%.1f)/2-%.1f", d->now.laneHalf, w, lbl_8055A488, 0.305f);
    }
    d->now.lateral = d->ideal->lateral;
    d->now.travel = d->ideal->travel;
    d->now.latSpeed = d->ideal->latSpeed;
    d->talk.f2 = 0;
    f32 speedScale = 0.5f;
    f32 ahead = MAX(lbl_8055A48C, 0.3f * d->now.speed);
    ILPos il;
    SampleIdealLineAhead(d->ideal, ahead, 0, 0, &d->drive.f50, &il);
    d->drive.f54 = speedScale;
    d->drive.ahead = il;
    if (d->drive.ahead.seg->type == 3) {
        d->drive.f50 = 40.0f;
    }
    if (il.seg) {
        V2 pos;
        V2 dir;
        il.Pos(&pos);
        il.Dir(&dir);
        f32 inv = 1.0f / (f32)sqrt(MagSq(dir));
        dir.x *= inv;
        dir.y *= inv;
        d->drive.linePos.x = pos.x;
        d->drive.linePos.y = pos.y;
        d->drive.lineSide.x = dir.y;
        d->drive.lineSide.y = -dir.x;
        d->drive.lineDir.x = dir.x;
        d->drive.lineDir.y = dir.y;
    }
}

void fn_801961F8(AIDriver* d, const char* why) {}

void fn_801961FC(AIDriver* d) {
    d->drive.target.speed = d->drive.target.speed * GetOrbitSpeedFactor(d->index);
    if (fn_801B89F8()) {
        d->flags |= 0x1150;
    }
}


void CalculateThrottleBrakeSplit(f32* outA, f32* outB, s32* sign, f32 a, f32 b, f32 c) {
    f32 x = (1.3333334f + (a - b)) / c;
    if ((f32)AbsD(a) < 0.1f) {
        *outB = 1.0f;
        *outA = 0.0f;
        *sign = 0;
        return;
    }
    if (AbsF(b) < 0.44444445f || SignBit(x) == SignBit(b)) {
        *outA = AbsF(x) / 4.905f;
        *outB = 0.0f;
    } else {
        *outA = 0.0f;
        *outB = AbsF(x) / 11.772001f;
    }
    *sign = a > 0.0f ? 1 : -1;
}

void IdleAiCar(AIDriver* d) {
    SetCarBrake(d->body, 1.0f);
    SetCarThrottle(d->body, 0.0f);
    fn_8018ADAC(d->body, 0.0f);
    fn_8018AE24(d->body, 0);
    gProxerPtr->SortCar(d->index);
    gProxerPtr->SetActive(d->index, 0);
}

void fn_8019639C(AIDriver* d) { fn_80194844(d); }

void UpdateActiveAiCar(AIDriver* d) {
    fn_801961F8(d, 0);
    f32 v = d->body->speed;
    lbl_8055E57C += 0.033366702f * v;
    gProxerPtr->SetActive(d->index, 1);
    fn_801958C4(d);
    fn_801959AC(d);
    UpdateAiStuckState(d);
}

void fn_80196DC4(AIDriver* d);

void fn_80196414(AIDriver* d) { fn_80196DC4(d); }

void fn_80196418(AIDriver* d) {
    switch (d->step) {
    case 0:
        fn_80195830(d);
        break;
    case 1:
        break;
    }
}

int IsPCar(int i) { return gCarBodies[i]->type == 'PCAR'; }

int IsPlayerCarBehind(int i) {
    s32 n = GetRacerCount();
    for (; i <= n; i++) {
        if (IsPCar(GetCarIdByPlace(i - 1))) {
            return 1;
        }
    }
    return 0;
}

void fn_801964D0(AIDriver* d) {
    DeityBlob* p = d->deity;
    if (IsPlayerCarBehind(p->State()->place)) {
        d->f2A7 = 1;
        if (RandomInt(3, 10) < 5) {
            fn_8018A174(d->body);
            f32 s = RandomInt(3, 2) ? -1.0f : 1.0f;
            CarBody* car = d->body;
            f32 v = car->mass;
            f32 k = 59.94f * (1000.0f * v) * s;
            RVec3 t;
            t.x = car->mtx.rot.x.x * k;
            t.y = car->mtx.rot.x.y * k;
            t.z = car->mtx.rot.x.z * k;
            d->body->AddTorque(t);
        }
    }
}

void GetGroundPointAndNormal(RVec3* pos, const RVec3* dir, int a);
void fn_8018AE2C(CarBody* car, f32 pitch);
void fn_8018AE34(CarBody* car, f32 roll);


// Steers the truck's attitude: in the air level it against up; on the ground pitch from height and speed.
void UpdateAiTruckAttitude(AIDriver* d) {
    if (d->body->airborne != 0) {
        return;
    }
    RVec3 up;
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    RVec3 pos = d->body->mtx.pos;
    GetGroundPointAndNormal(&pos, &up, 0);
    f32 h = MaxF(0.0f, d->body->mtx.pos.y - pos.y);
    f32 vy = MinF(d->body->vel.y, -0.01f);
    bool air = -h / vy < 1.0f;
    f32 gain = 5.0f;
    if (air) {
        f32 a = gain * PSVECDotProduct(&up, &d->body->mtx.rot.z);
        a = MinF(1.0f, a);
        fn_8018AE2C(d->body, MaxF(a, -1.0f));
        a = gain * PSVECDotProduct(&up, &d->body->mtx.rot.x);
        a = MinF(1.0f, a);
        fn_8018AE34(d->body, MaxF(a, -1.0f));
    } else {
        f32 range = 1.0f;
        f32 k = MinF(1.0f, AiRamp((f32)__fabs(d->ctl.steer), 0.0f, range));
        k = MaxF(k, 0.0f);
        f32 a = gain * (d->body->mtx.rot.z.y - Lerp(0.7f, -0.4f, k));
        a = MinF(1.0f, a);
        fn_8018AE2C(d->body, MaxF(a, -1.0f));
        fn_8018AE34(d->body, 0.0f);
    }
}

void UpdateAiCarControls(AIDriver* d);
void UpdateAiStuckRecovery(AIDriver* d);

void fn_801967A4(AIDriver* d) {
    switch (d->step) {
    case 0:
        UpdateAiCarControls(d);
        UpdateAiTruckAttitude(d);
        break;
    case 1:
        UpdateAiStuckRecovery(d);
        break;
    }
}

void fn_801967FC(AIDriver* d) {
    d->talk.f4 = 0;
    if (d->f250) {
        d->f254 *= 0.96040004f;
        return;
    }
    f32 v = 0.01f + d->f254;
    d->f254 = 1.0f < v ? 1.0f : v;
}

}  // extern "C"

// AI drivers gathered for one update pass.
struct CarList {
    s32 count;   // offset 0x0
    AIDriver* cars[8]; // offset 0x4
    void Add(AIDriver* d) { cars[count++] = d; }
};

extern "C" {
int fn_801796B4(void);
int EvaluateBuildQueryCase(int car);

// Updates every active AI driver: paused/scripted ones only get the base update and path step, the rest
// run the full pipeline; then each listed driver's v48.
void UpdateAiDrivers(void) {
    CarList full;
    CarList hold;
    int paused;
    int k;
    int i;
    AIDriver* d;
    full.count = 0;
    hold.count = 0;
    paused = fn_801796B4();
    for (i = 0; i < 8; i++) {
        d = gAiDrivers[i];
        if (d && EvaluateBuildQueryCase(i) && d->connected) {
            if (paused || d->asleep) {
                hold.Add(d);
            } else {
                full.Add(d);
            }
        }
    }
    for (k = 0; k < hold.count; k++) {
        fn_8019639C(hold.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        fn_8019639C(full.cars[k]);
    }
    for (k = 0; k < hold.count; k++) {
        IdleAiCar(hold.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        UpdateActiveAiCar(full.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        fn_80196414(full.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        fn_80196418(full.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        fn_801967A4(full.cars[k]);
    }
    for (k = 0; k < full.count; k++) {
        fn_801967FC(full.cars[k]);
    }
    for (k = 0; k < lbl_804349E0.count; k++) {
        lbl_804349E0.items[k]->v48();
    }
}

void fn_80196A9C(AIDriver* d) { UpdateAiDrivers(); }

extern const f32 lbl_80562250[2];  // phase ends: 0.1 s, 1 s
const f32 lbl_80562250[2] = {0.1f, 1.0f};
void RequestCarGear(void* car, int v);
void fn_8018ADC4(void* car, f32 v);

// Start-line launch: a first push, then hold the line until the other car is ready.
void UpdateAiStuckRecovery(AIDriver* d) {
    f32 t = d->now.time - d->stepTime;
    int phase;
    for (phase = 0; phase < 2; phase++) {
        if (t < lbl_80562250[phase]) {
            break;
        }
    }
    CbWheel* o = d->wheels;
    if (!o[3].grounded || !o[2].grounded) {
        phase = -1;
    }
    switch (phase) {
    case 0: {
        CarBody* car = d->body;
        RVec3 f;
        AiScale(&f.x, &car->world.rot.z.x, -44500.0f);
        d->Body()->AddForceAt(&f, &d->body->world.pos);
    }
    case 1: {
        V2 v;
        v.x = 0.0f;
        v.y = 1.0f;
        f32 ax;
        f32 ay;
        ay = d->drive.dir.y;
        ax = d->drive.dir.x;
        f32 s = -(v.y * ax + -v.x * ay);
        s = MIN(1.0f, s);
        s = MAX(s, -1.0f);
        fn_8018ADAC(d->body, s);
        RequestCarGear(d->body, -1);
        SetCarBrake(d->body, 0.0f);
        fn_8018ADC4(d->body, 1.0f);
        if ((f32)__fabs(d->now.speed) < 4.4444447f) {
            SetCarThrottle(d->body, 1.0f);
        }
        if (d->now.speed < 4.4444447f) {
            fn_8018ADC4(d->body, 0.0f);
            CarBody* car = d->body;
            RVec3 g;
            AiScale(&g.x, &car->world.rot.z.x, -31149.998f);
            d->Body()->AddForceAt(&g, &d->body->world.pos);
        }
        break;
    }
    case -1:
        break;
    default:
        d->step = d->nextStep;
        d->nextStep = 2;
        break;
    }
}

extern "C" int __fpclassifyf(f32 x);

static inline int IsNan(f32 x) { return __fpclassifyf(x) == 1; }
static inline int IsFinite(f32 x) { return __fpclassifyf(x) > 2; }

void fn_80196C90(AIDriver* d) {
    d->pass.nudge *= d->pass.nudgeDecay;
    int any = 0;
    if (d->avoid.right.valid || d->avoid.left.valid) {
        any = 1;
    }
    if (any) {
        if (SignBit(d->avoid.x) == SignBit(d->pass.nudge)) {
            d->pass.nudge *= 0.80999994f;
        }
    }
    if ((f32)AbsD(d->pass.nudge) < (f32)AbsD(d->pass.lastNudge)) {
        f32 t = d->pass.nudgeTime;
        int ok = 0;
        if (!IsNan(t) && IsFinite(t)) {
            ok = 1;
        }
        if (!ok) {
            d->pass.nudgeTime = d->now.time + GetRandomFloatInRange(3, gAiPassHysteresisMin, gAiPassHysteresisMax);
        }
    }
    d->pass.lastNudge = d->pass.nudge;
}

extern "C" void GetPairRelativePos(Pair* p, int car, V2* out);
void GetProxerPairVelocity(Pair* p, int car, V2* out);
int fn_8019799C(AIDriver* d, const NearCar* p);
int fn_8019703C(AIDriver* d, const NearCar* p);
int fn_80197FE4(AIDriver* d, const NearCar* p);

// How many nearby cars each check may react to per frame.
struct NearBudget {
    s32 avoid;
    s32 block;
    s32 draft;
};

static const NearBudget kNearBudget = {4, 0, 8};

// Resets the avoidance state and runs the nearby cars (closest first) through the avoid / block / draft
// checks, each with its own budget.
void fn_80196DC4(AIDriver* d) {
    fn_80196C90(d);
    f32 half = d->now.laneHalf;
    d->avoid.left.valid = 0;
    d->avoid.right.valid = 0;
    d->tail.valid = 0;
    d->tail.count = 0;
    d->avoid.left.count = 0;
    d->avoid.left.best = -1000.0f;
    d->avoid.right.count = 0;
    d->avoid.right.best = 1000.0f;
    d->avoid.right.valid = 0;
    d->avoid.left.valid = 0;
    f32 lo = -half;
    d->avoid.lo = lo;
    d->avoid.laneLo = lo;
    d->avoid.hi = half;
    d->avoid.laneHi = half;
    d->pass.valid = 0;
    d->pass.speed = 0.0f;
    gProxerPtr->SortCar(d->index);
    NearBudget budget = kNearBudget;
    int me;
    int n = gProxerPtr->count - 1;
    for (int i = 0; i < n; i++) {
        me = d->index;
        Pair* p = gProxerPtr->Rec(me)->table[gProxerPtr->count * 2 + i];
        if (!p || !(me == p->a ? p->aFlag : p->bFlag)) {
            break;
        }
        NearCar nc(p, me);
        if (nc.pair->close) {
            if (budget.avoid > 0 && fn_8019703C(d, &nc)) {
                budget.avoid--;
            }
        } else {
            if (budget.draft > 0 && fn_80197FE4(d, &nc)) {
                budget.draft--;
            }
            if (budget.block > 0 && fn_8019799C(d, &nc)) {
                budget.block--;
            }
        }
    }
}

int fn_8019700C(int car) {
    AIDriver* o = gAiDrivers[car];
    int r = 1;
    if (o && o->connected) {
        r = 0;
    }
    return r;
}

int fn_8019703C(AIDriver* d, const NearCar* p) {
    f32 z;
    f32 x;
    f32 ax;
    int any = 0;
    z = p->rel.y;
    x = p->rel.x;
    int fast = d->now.speed > 2.2222223f;
    ax = (f32)__fabs(x);
    bool near = ax < lbl_8055A488 + 1.1f * lbl_8055A488;
    if (!(d->flags & 1) && fast && near) {
        if (x > 0.0f) {
            f32 v = d->now.lateral + x;
            if (v < d->avoid.right.best) {
                d->avoid.right.best = v;
                d->avoid.right.hit = *p;
                d->avoid.right.valid = 1;
                any = 1;
            }
        } else {
            f32 v = d->now.lateral + x;
            if (v > d->avoid.left.best) {
                d->avoid.left.best = v;
                d->avoid.left.hit = *p;
                d->avoid.left.valid = 1;
                any = 1;
            }
        }
    }
    if (any) {
        d->avoid.x = x;
        d->avoid.y = z;
        d->avoid.car = p->other;
    }
    if (x > 0.0f) {
        d->avoid.right.count++;
    } else {
        d->avoid.left.count++;
    }
    return 0;
}

/* Helper name unproven */
static inline V2 LerpV2(f32 k, f32 xv, f32 yv, const V2& b) {
    V2 r;
    r.y = Lerp(yv, b.y, k);
    r.x = Lerp(xv, b.x, k);
    return r;
}

void fn_801971AC(AIDriver* d, V2* io) {
    if (d->pitStep && d->mode != 1) {
        d->pitBlend += 0.008341676f;
        f32 k = d->pitBlend;
        f32 off = d->pitLine;
        V2 tgt;
        tgt.x = d->drive.linePos.x + d->drive.lineSide.x * off;
        tgt.y = d->drive.linePos.y + d->drive.lineSide.y * off;
        f32 xv = io->x;
        f32 yv = io->y;
        V2 c = LerpV2(k, xv, yv, tgt);
        io->x = c.x;
        io->y = c.y;
    }
}

f32 DotVec2Difference(const V2* n, const V2* a, const V2* b);


void SteerAIAroundObstacles(AIDriver* d, V2* io) {
    if (d->now.speed > 4.4444447f) {
        s32 o = GetOrbitSuicide(d->index);
        CarBody* car = d->body;
        V2 hit;
        V2 dir;
        dir.x = car->world.rot.x.x;
        dir.y = car->world.rot.x.z;
        f32 l = (f32)sqrt(dir.x * dir.x + dir.y * dir.y);
        l = 0.01f > l ? 0.01f : l;
        f32 inv = 1.0f / l;
        dir.x *= inv;
        dir.y *= inv;
        if (FindAIObstacleGap(d->body, &hit, 0, o)) {
            f32 t = d->now.time;
            f32 lo = t - 0.9f;
            f32 hi = 0.066733405f + d->times.f1F8;
            t = t < hi ? t : hi;
            t = t > lo ? t : lo;
            d->times.f1F8 = t;
            d->f20C = DotVec2Difference(&dir, &hit, io);
            io->x = hit.x;
            io->y = hit.y;
            if (d->now.speed > 40.0f) {
                d->flags |= 0x40;
            }
            d->flags |= 0x800;
        } else {
            f32 dt = d->now.time - d->times.f1F8;
            if (dt < 0.9f) {
                f32 k = d->f20C * (1.0f - dt / 0.9f);
                io->x = io->x + dir.x * k;
                io->y = io->y + dir.y * k;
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

void CheckAiCrowdedSides(AIDriver* d);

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
// PROVISIONAL-AICAR-NEIGHBOR-BAND-OWNERS: actual push-band update inputs.
// Original private helper/API ownership unproven; no compiler option is added.
static inline void NarrowPushBand(AIDriver* d, f32 push) {
        if (push > 0.0f) {
            f32 lo = d->now.lateral + push;
            d->avoid.lo = d->avoid.lo > lo ? d->avoid.lo : lo;
        } else if (push < 0.0f) {
            f32 hi = d->now.lateral + push;
            d->avoid.hi = d->avoid.hi < hi ? d->avoid.hi : hi;
        }
}
void fn_8019743C(AIDriver* d, AITarget* out) {
    f32 diff = 0.0f;
    int decay = 1;
    int any = 0;
    if (d->avoid.right.valid || d->avoid.left.valid) {
        any = 1;
    }
    if (any) {
        CheckAiCrowdedSides(d);
        if (d->avoid.left.valid) {
            // PROVISIONAL: names for real neighbor-center and previous-bound values.
            f32 c0 = d->avoid.left.hit.rel.x;
            f32 relativeCenter = (c0 + Mul(0.5f, d->avoid.left.hit.vel.x));
            f32 priorLimit = d->avoid.lo;
            f32 lo = (0.61f + lbl_8055A488) + (d->now.lateral + relativeCenter);
            d->avoid.lo = priorLimit > lo ? priorLimit : lo;
        }
        if (d->avoid.right.valid) {
            // PROVISIONAL: names for real neighbor-center and previous-bound values.
            f32 c0 = d->avoid.right.hit.rel.x;
            f32 relativeCenter = (c0 + Mul(0.5f, d->avoid.right.hit.vel.x));
            f32 priorLimit = d->avoid.hi;
            f32 hi = (d->now.lateral + relativeCenter) - (0.61f + lbl_8055A488);
            d->avoid.hi = priorLimit < hi ? priorLimit : hi;
        }
        NarrowPushBand(d, d->avoid.push);
        NearCar* side;
        u32 blocked = 0;
        side = 0;
        f32 k = 2.0f;
        if (d->avoid.hi < d->avoid.lo) {
            int lcar;
            int which;
            u8 leftHit = d->avoid.left.valid;  // read once: retail tests the loaded byte in both arms
            if (leftHit && d->avoid.right.valid) {
                int rcar = d->avoid.right.hit.other;
                lcar = d->avoid.left.hit.other;
                int yields = ((fn_80193110(d, lcar) & 0xFF) << 1) | (fn_80193110(d, rcar) & 0xFF);
                if (yields != 0 && yields != 3) {
                    which = (yields >> 1) & 1;
                    side = which ? &d->avoid.right.hit : &d->avoid.left.hit;
                    int car = side->other;
                    blocked = fn_8019309C(d, car, fn_801930DC(d, car)) == 0;
                } else {
                    int v;
                    if ((yields & 2) && (v = fn_801930DC(d, d->avoid.left.hit.other)) != 0) {
                        which = 1;
                        v = 1;
                    } else if ((yields & 1) && (v = fn_801930DC(d, d->avoid.right.hit.other)) != 0) {
                        which = 0;
                        v = 1;
                    } else {
                        which = 1;
                        v = 0;
                    }
                    side = which ? &d->avoid.right.hit : &d->avoid.left.hit;
                    blocked = fn_8019309C(d, side->other, v) == 0;
                }
            } else {
                which = leftHit == 0;
                side = leftHit ? &d->avoid.left.hit : &d->avoid.right.hit;
                blocked = fn_8019309C(d, side->other, 1) == 0;
            }
            if (which != 0) {
                d->avoid.hi = d->avoid.lo;
            } else {
                d->avoid.lo = d->avoid.hi;
            }
        } else {
            if (d->avoid.left.valid && (u8)fn_80193110(d, d->avoid.left.hit.other)) {
                k *= 2.0f;
            }
            if (d->avoid.right.valid && (u8)fn_80193110(d, d->avoid.right.hit.other)) {
                k *= 2.0f;
            }
        }
        if (blocked) {
            f32 room = side->rel.y;
            if (d->talk.f1 || room < 0.61f) {
                d->flags |= 0x40;
            }
        }
        f32 pos = d->now.lateral + 0.5f * d->now.latSpeed;
        if (pos < d->avoid.lo) {
            diff = d->avoid.lo - pos;
        } else if (pos > d->avoid.hi) {
            diff = d->avoid.hi - pos;
        }
        if ((f32)__fabs(diff) > 0.01f) {
            if (fn_8019700C(d->avoid.car)) {
                d->flags |= 0x40;
                out->speed -= 2.2222223f;
            }
            d->avoid.line = d->now.lateral + diff;
            d->avoid.push = 0.0f;
            f32 t = FAbs(diff) / 0.61f;
            t = Clamp01(t);
            f32 cur = d->avoid.weight;
            if (cur < t) {
                f32 m = 1.0f - 0.01f * k;
                d->avoid.weight = t + m * m * (cur - t);
            } else {
                d->avoid.weight = t + 0.997f * 0.997f * (cur - t);
            }
            decay = 0;
        } else {
            d->avoid.push = 0.0f;
        }
    } else {
        d->avoid.push = 0.0f;
    }
    if (d->avoid.weight > 0.05f) {
        // The target still tests the line-switch blend (now - switch time < length) here and drops the result,
        // like the dead spin clamp in cardmg DetachWheelFromCar; the original's use of it is unknown.
        // PROVISIONAL: the blend picks the line record the target point is read from (both arms the same here).
        // The empty arm is a register copy that only disappears after scheduling, and the avoidance offset (0xE4)
        // is read after the join: retail's order (an `at` read before the test, as before, scheduled it early).
        int blend = d->now.time - d->lines.switchTime < 1.5f;
        AIDriver* line = d;
        if (blend) {
            line = d;
        }
        f32 at = d->avoid.line;
        d->f250 = 1;
        V2 ex;
        V2C tgt;
        tgt.x = line->drive.linePos.x + line->drive.lineSide.x * at;
        tgt.y = line->drive.linePos.y + line->drive.lineSide.y * at;
        ex.x = tgt.x;
        f32 xv = ((V2*)out)->x;
        f32 yv = ((V2*)out)->y;
        V2 c = BlendAvoidanceSnapshot(d->avoid.weight, xv, yv, tgt, ex.x);
        ((V2*)out)->x = c.x;
        ((V2*)out)->y = c.y;
    }
    if (decay) {
        d->avoid.weight *= 0.99f * 0.99f;
    }
}

void ConsiderFollowTarget(AIDriver* d, s32 id, f32 a, f32 b, f32 c);

int fn_8019799C(AIDriver* d, const NearCar* p) {
    int id;
    int r = 0;
    int same;
    int ok;
    double ax;
    f32 v;
    f32 dist;
    f32 lim;
    f32 w;
    if (d->flags & 2) {
        return 0;
    }
    ok = 1;
    v = -p->vel.y;
    id = p->other;
    if (!(v > 4.4444447f)) {
        same = 0;
        if (id == d->tail.car && v > 2.2222223f) {
            same = 1;
        }
        if (!same) {
            ok = 0;
        }
    }
    if (ok && id != d->rival) {
        v = GetPredictedLineX(p);
        ax = __fabs(v);
        lim = d->now.lateral + p->rel.x;
        dist = (f32)ax;
        w = 5.0f + d->now.laneHalf;
        dist = dist < lim ? dist : lim;
        if (dist < w) {
            ConsiderFollowTarget(d, id, p->pair->time, v, p->vel.y);
            r = 1;
        }
    }
    return r;
}

void ConsiderFollowTarget(AIDriver* d, s32 id, f32 a, f32 b, f32 c) {
    d->tail.count++;
    int ok = 1;
    if (d->tail.valid) {
        ok = d->tail.time > a;
    }
    if (ok) {
        d->tail.time = a;
        CarBody* rb = GetRaceCarRec(id);
        V2 v;
        v.x = rb->world.rot.z.x;
        v.y = rb->world.rot.z.z;
        IdealFollower* o = GetDeityCar(id)->Ideal();
        if (o) {
            d->tail.valid = 1;
            f32 ox;
            f32 vy;
            f32 oy;
            f32 vx;
            vy = v.y;
            oy = o->perp.y;
            ox = o->perp.x;
            vx = v.x;
            f32 s = 1.1f * (ox * vx + oy * vy);
            d->tail.side = b;
            d->tail.car = id;
            d->tail.f108 = d->now.lateral + d->now.latSpeed * a;
            d->tail.relSpeed = c;
            d->tail.f104 = s;
        }
    }
}

static inline int SignDiffers(f32 a, f32 b) { return SignBit(a) != SignBit(b); }

static inline void FollowingLineValue(AIDriver* d, f32 gap, f32 dir, f32 cur, f32& result) {
    f32 to = d->tail.side - gap * dir;
    f32 from = d->now.lateral;
    f32 t = Clamp01(InvLerp(0.0f, d->tail.time, cur));
    result = from + t * (to - from);
}

// Following: while the driver tails another car (0xFC), pick the side to pass on, ease the lateral line toward a
// point beside it and match its speed; then pull the target point toward the follow line by the follow weight,
// which fades out once the car is no longer close.

void SteerAroundFollowedCar(AIDriver* d, AITarget* out) {
    int fade = 1;
    f32 lo = lbl_8055A488;
    f32 hi = 1.1f * lbl_8055A48C;
    AITarget* followingDestination;
    if (d->tail.valid) {
        if (d->tail.time < 4.0f || d->tail.count > 1) {
            fn_8019315C(d, d->tail.car);
            f32 side;
            f32 k = FAbs(d->tail.f104);
            f32 w = lo + k * (hi - lo);
            int mine = 0;
            AIDriver* o = gAiDrivers[d->tail.car];
            if (o && d->index == o->tail.car) {
                mine = 1;
            }
            f32 off;
            side = d->tail.side;
            off = side - d->tail.f108;
            f64 sideMagnitude = __fabs(side);
            f32 margin = 0.6f * (lbl_8055A488 + w);
            int wide = (f32)sideMagnitude > d->now.laneHalf - margin;
            if (wide && SignDiffers(off, side) && !mine) {
                off = side > 0.0f ? 1.0f : -1.0f;
            }
            int moved = 0;
            if (d->tail.car != d->tail.lastCar || d->tail.time > 1.1f) {
                moved = 1;
            }
            if (moved) {
                d->tail.f10C = off;
            }
            f32 gap = 0.915f + 0.5f * (w + lbl_8055A488);
            if (FAbs(off) < gap) {
                int busy = 0;
                if (d->avoid.right.valid || d->avoid.left.valid) {
                    busy = 1;
                }
                if (busy && SignDiffers(off, d->avoid.x)) {
                    fn_8019309C(d, d->avoid.car, 0);
                }
                f32 currentOffset = d->drive.f54;
                f32 dir = d->tail.f10C > 0.0f ? 1.0f : -1.0f;
                f32 followingLine;
                FollowingLineValue(d, gap, dir, currentOffset, followingLine);
                d->tail.line = followingLine;
                f32 u = Clamp01(AiRamp(d->tail.time, 4.0f, -3.3f));
                d->tail.weight = Lerp(d->tail.weight, Lerp(0.0f, 1.0f, u), 0.5f);
                if (!fn_80193184(d, d->tail.car)) {
                    f32 base = d->now.speed + d->tail.relSpeed;
                    out->speed = Lerp(out->speed, Lerp(base, out->speed, 0.9f / (f32)d->tail.count),
                                          d->tail.weight);
                }
                fade = 0;
            }
            followingDestination = out;
        } else {
            followingDestination = out;
        }
    } else {
        d->tail.car = -1;
        d->tail.lastCar = -1;
        followingDestination = out;
    }
    out = followingDestination;
    if (d->tail.weight > 0.05f) {
        f32 at = d->tail.line;
        d->f250 = 1;
        V2 tgt;
        tgt.x = d->drive.linePos.x + d->drive.lineSide.x * at;
        tgt.y = d->drive.linePos.y + d->drive.lineSide.y * at;
        f32 xv = ((V2*)out)->x;
        f32 yv = ((V2*)out)->y;
        V2 c = LerpV2(d->tail.weight, xv, yv, tgt);
        ((V2*)out)->x = c.x;
        ((V2*)out)->y = c.y;
    }
    if (fade) {
        d->tail.weight *= 0.972196f;
    }
}

void fn_8019813C(AIDriver* d, const NearCar* p, f32 a, f32 b);

/* Helper name unproven: clears the flag when the slot's object has byte 0x2A5 set; the boundary is needed (in place: fn_80197FE4 99.01 -> 98.66) */
static inline int UnlessFlagged(const NearCar* p, int c5) {
    AIDriver* o = gAiDrivers[p->other];
    if (o && o->asleep) {
        c5 = 0;
    }
    return c5;
}

static inline int AdmissionWindow(f32 x, f32 limit, int forward) {
    int result = 0;
    int within = 0;
    if (x < limit && x > -5.0f * lbl_8055A48C) {
        within = 1;
    }
    if (within && forward) {
        result = 1;
    }
    return result;
}

static inline f32 PredictedComponent(f32 position, f32 velocity, f32 time) { return position + time * velocity; }

int fn_80197FE4(AIDriver* d, const NearCar* p) {
    int r = 0;
    if (!(d->flags & 4)) {
        int b = 1;
        s32 st = d->mode;
        f32 hi = 1.2f * lbl_8055A488;
        f32 lim = lbl_8055A48C + 5.0f * lbl_8055A48C;
        if (st != 0 && st != 3) {
            b = 0;
        }
        f32 k = b ? 0.5f : 1.0f;
        f32 lateralVelocity = p->vel.x;
        f32 z = PredictedComponent(p->rel.x, lateralVelocity, k);
        d->pass.f134 = k;
        f32 x = PredictedComponent(p->rel.y, p->vel.y, k);
        int c1 = p->rel.y > 0.5f * lbl_8055A48C;
        int c2 = AdmissionWindow(x, lim, c1);
        bool c4 = (f32)__fabs(z) < hi;
        int c5 = 1;
        c5 = UnlessFlagged(p, c5);
        if (c5 && c2 && c4) {
            fn_8019813C(d, p, p->rel.y, x);
            r = 1;
        }
    }
    return r;
}

void fn_8019813C(AIDriver* d, const NearCar* p, f32 a, f32 b) {
    int ok = 1;
    if (d->pass.valid && a > d->pass.dist) {
        ok = 0;
    }
    if (ok) {
        d->pass.valid = 1;
        d->pass.nextDist = b;
        d->pass.dist = a;
        d->pass.side = p->rel.x;
        f32 h = p->vel.y;
        d->pass.carSpeed = (d->now.speed + h) - 0.8888889f;
        d->pass.car = p->other;
    }
}


// Lane blending while passing: eases the target lines towards the pass line (by how far into the pass zone the
// car is) and, when the pass slows down, nudges the lateral offset away from the other car.
/* Helper name unproven: the tail of fn_801981A0; the boundary is needed (in place: fn_801981A0 99.14 -> 98.84 with b as a local, 97.71 with d->pass.f134 written out) */
// PROVISIONAL: original passing input query names/existence unproven.
static inline f32 PassingEaseLow(void) { return lbl_8055A48C; }
static inline f32 PassingBaseSpeed(const AIDriver* d) { return d->pass.carSpeed; }

static inline void EaseAndNudge(AITarget* t, f32 b, AIDriver* d, f32 lo, f32 hi, f32 x) {
    f32 y = t->k;
    f32 k = Clamp01((d->pass.nextDist - lo) / (hi - lo));
    t->k = b + (y - b) * k;
    if (d->avoid.right.valid) {
        d->pass.hold = 30;
    }
    if (d->pass.hold == 0 && d->mode != 3) {
        f32 hi = 10.0f;
        f32 span = hi - 1.0f;
        f32 lim = 4.0f * lbl_8055A488 * gAiPushoutFactor;
        f32 r = span * ((x - d->pass.carSpeed) - 13.333333f) / 26.666666f;
        r = span < r ? span : r;
        r = r > 0.0f ? r : 0.0f;
        r = 1.0f + r;
        int go = 0;
        if (d->pass.nudgeTime < 0.0f || d->now.time > d->pass.nudgeTime) {
            go = 1;
        }
        if (go) {
            d->pass.nudgeTime = -1.0f;
            f32 side = d->turn == 1 ? -1.0f : 1.0f;
            f32 sgn = d->pass.side - 0.305f * (2.0f * side) > 0.0f ? 1.0f : -1.0f;
            // PROVISIONAL-AICAR-NUDGE-NEGATIVE-LOCAL: actual negative sign value.
            // Original unary-result scope unproven; inherited helper/type/layout debt retained.
            f32 negativeSign = -sgn;
            f32 p = d->pass.nudge + 0.08f * r * negativeSign;
            p = lim < p ? lim : p;
            p = p > -lim ? p : -lim;
            d->pass.nudge = p;
        }
    }
}

void fn_801981A0(AIDriver* d, AITarget* t) {
    f32 a;
    if (d->pass.hold > 0) {
        d->pass.hold--;
    }
    if (d->pass.valid) {
        if (d->pass.car != d->pass.lastCar) {
            d->pass.nudgeDecay = GetRandomFloatInRange(3, gAiMinHangout, gAiMaxHangout);
            d->pass.lastCar = d->pass.car;
        }
        f32 lo = PassingEaseLow();
        f32 hi = lo + 0.8f * d->tuning.cur.pushSens * lo;
        int ok = 1;
        if (d->tail.valid && d->tail.car == d->pass.car) {
            ok = 0;
        }
        if (d->pass.car != d->rival && ok) {
            // PROVISIONAL: name/scope of the existing double fabs result unproven.
            // The original f32 narrowing stays at the comparison.
            f64 absoluteDeviation = __fabs(d->pass.side);
            if ((f32)absoluteDeviation < gAiPushLatSensitivity * lbl_8055A488) {
                f32 x = t->speed;
                a = PassingBaseSpeed(d);
                f32 k = Clamp01((d->pass.nextDist - lo) / (hi - lo));
                // PROVISIONAL: shared result name/scope unproven; both real stores consume it.
                f32 easedSpeed = a + (x - a) * k;
                d->pass.speed = t->speed = easedSpeed;
                EaseAndNudge(t, d->pass.f134, d, lo, hi, x);
            }
        }
    }
    d->pass.f154 = 0;
}

void CheckAiCrowdedSides(AIDriver* d) {
    SideHit* l = &d->avoid.left;
    SideHit* r = &d->avoid.right;
    if (l->valid + r->valid + 1 > (int)d->tuning.cur.checks) {
        int z = d->turn == 0;
        if (z && l->valid) {
            fn_80193138(d, l->Car());
        } else if (!z && r->valid) {
            fn_80193138(d, r->Car());
        }
    }
}

void fn_8018AE08(void* car);
void SetCarHandbrake(void* car, f32 v);
int HasOrbitInfTurbo(int i);
int HasOrbitTree(int i);
int GetOrbitLowGravity(int i);
int fn_80167728(int i);
int GetOrbitTurboTap(void);
int IsAboveOrbitThrottle(f32 throttle);
f32 fn_801DCF48(RVec3* n, f32 x, f32 z);
void PSVECCrossProduct(const void* a, const void* b, void* out);

static inline f32 Ramp(f32 x, f32 lo, f32 range) { return (x - lo) / range; }

static inline f32 ControlsLateral(const V2& v, AIDriver* d) {
    f32 ay = d->drive.dir.y;
    f32 ax = d->drive.dir.x;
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
            f32 t = Clamp01(Ramp((f32)__fabs(stopped), 0.0f, 0.05f));
            throttle = Lerp(1.0f, 0.0f, t);
            steer = (lat + 0.9f * d->body->avel.y) / d->f24C;
            steer = MIN(1.0f, steer);
            steer = MAX(steer, -1.0f);
        } else {
            steer = lat / d->f24C;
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
    fn_801961FC(d);
    if (d->pass.speed != 0.0f) {
        d->drive.target.speed = MIN(d->drive.target.speed, d->pass.speed);
    }
    s32 sign = 1;
    CarBody* car = d->body;
    CalculateThrottleBrakeSplit(&throttle, &brake, &sign, d->drive.target.speed, PSVECDotProduct(&car->mtx.rot.z, &car->vel), d->drive.target.k);
    f32 grip = 0.0f;
    if (d->mode == 1 && fn_801B3064() < d->now.time) {
        brake = 0.0f;
        CarBody* c = d->body;
        f32 speed = PSVECDotProduct(&c->mtx.rot.z, &c->vel);
        f32 hi = 3.5555556f + d->drive.target.speed;
        f32 lo = 1.3333334f + d->drive.target.speed;
        f32 t = Clamp01((speed - lo) / (hi - lo));
        grip = Lerp(0.0f, 1.0f, t);
        f64 absSpeed = __fabs(d->drive.target.speed);
        f32 speedMagnitude = (f32)absSpeed;
        if (speedMagnitude <= __float_epsilon[0]) {
            brake = 1.0f;
        }
    }
    if (d->talk.f8) {
        if (--d->talk.f8 > 10) {
            f32 gap = d->tuning.cur.checks < 2.0f ? 13.333333f : 4.4444447f;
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
        if (d->now.speed > 8.888889f) {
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
        fn_8018AE08(d->body);
    } else {
        RequestCarGear(d->body, sign);
    }
    fn_8018ADC4(d->body, full);
    if (sign == -1) {
        CarBody* c = d->body;
        if (c->airborne >= 3 && c->speed < 17.777779f) {
            f32 k = -17800.0f * Clamp01(throttle);
            RVec3 f;
            f.x = c->mtx.rot.z.x * k;
            f.y = c->mtx.rot.z.y * k;
            f.z = c->mtx.rot.z.z * k;
            d->body->AddForceAt(&f, &c->mtx.pos);
        }
    }
    if ((d->flags & 0x140) == 0x140) {
        fn_801942F0(d, 0);
        SetCarHandbrake(d->body, 1.0f);
    } else {
        SetCarHandbrake(d->body, grip);
    }
    int pit = 0;
    if (d->body->f1F0 == 0x50) {
        f32 own = d->now.time;
        f32 other = d->Body()->f26D8;
        if (own - other < 3.0f) {
            pit = 1;
        }
    }
    if (pit) {
        d->flags |= 0x800;
    }
    if (!(d->flags & 0x800)) {
        if (HasOrbitInfTurbo(d->index)) {
            d->body->f25A0 = 0.0f;
        }
        f32 wait = 4.0f;
        int on = ((s32)fn_801769CC()->type >> 19) & 1;
        int late = 0;
        if (d->now.time > d->times.overheat && d->body->f1F0 != 0x50) {
            late = 1;
        }
        if (on && d->now.time - d->times.turbo > wait) {
            int tap = GetOrbitTurboTap();
            int go = IsAboveOrbitThrottle(d->ctl.throttle) && (!tap || d->now.time - d->times.f204 > 0.016683351f);
            int heat = d->body->f25A0 >= 0.55f;
            if (go) {
                if (!heat || late) {
                    d->flags |= 0x400;
                    d->times.turbo = -1000.0f;
                } else if (d->times.turbo < 0.0f) {
                    d->times.turbo = d->now.time;
                }
            }
            int air = d->body->f2588 > 0.0f;
            if (air) {
                f32 r = fn_80193D20();
                f32 now = d->now.time;
                d->times.turbo = now;
                d->times.overheat = now + r;
            }
        }
    }
    fn_8018AE24(d->body, (d->flags >> 10) & 1);
    if (HasOrbitTree(d->index)) {
        d->body->nAdded = 0;
    } else {
        d->body->nAdded = d->body->nSub;
    }
    if (GetOrbitLowGravity(d->index)) {
        d->body->f5F0 = 0.0f;
    } else {
        d->body->f5F0 = 1.0f;
    }
    f32 v = d->now.speed;
    if (v > 44.444447f) {
        f32 over = MIN(0.88977873f, d->drive.target.speed - v);
        over = MAX(over, 0.0f);
        if (over > 0.0f && (f32)__fabs(steer) < 0.05f && fn_80167728(d->index)) {
            CarBody*& downhillCar = car;
            downhillCar = d->body;
            RVec3 n;
            fn_801DCF48(&n, downhillCar->mtx.pos.x, downhillCar->mtx.pos.z);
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
            d->body->AddForceAt(&dir, &downhillCar->mtx.pos);
        }
    }
}

static inline void RemoveFromList(ListedDriver* d) {
    for (int i = 0; i < lbl_804349E0.count; i++) {
        if (lbl_804349E0.items[i] == d) {
            lbl_804349E0.items[i] = lbl_804349E0.items[--lbl_804349E0.count];
            break;
        }
    }
}

}  // extern "C"

ListedDriver::~ListedDriver(void) { RemoveFromList(this); }

extern "C" {

void fn_80198E7C(int car) {
    AIDriver* o = gAiDrivers[car];
    if (o->connected) {
        fn_801964D0(o);
    }
}

void fn_80198EA0(int car) { fn_80198E7C(car); }

}  // extern "C"

u32 AIDriver::Flags(void) { return 0; }

