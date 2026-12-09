// Player car driver (0x8018FB18-0x8019309C): the PlayerDriver/LocalCar side of the car code - input
// to throttle/steer/brake, replay packet recording ("replaypkt"), force-feedback jolts ("ff_jolt"),
// the hybrid control mode, and the per-car wrapper objects that forward to the physics car. Written
// against field offsets at first; the large routines are still stubs. Names are guesses apart from the
// strings.
#include "game/common.h"
#include "game/axisrow.h"
#include "game/buildquery.h"
#include "game/proxer.h"
#include "game/raceopts.h"
#include "game/rvec.h"
#include "game/rigid.h"
#include "game/carbody.h"
#include "game/deity.h"
#include "game/idealline.h"
#include <string.h>
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include "game/units.h"



#define F32(p, o) (*(f32*)((u8*)(p) + (o)))
#define S32(p, o) (*(s32*)((u8*)(p) + (o)))
#define U32(p, o) (*(u32*)((u8*)(p) + (o)))

struct PFlags {
    u8 lvl : 3;
    u8 b4 : 1;
    u8 b3 : 1;
    u8 b2 : 1;
    u8 b1 : 1;
    u8 b0 : 1;
};

#define PF(p) ((PFlags*)((u8*)(p) + 7))

// The PhysDriver input interface (__vt__10PhysDriver: SetMaxGear at 0x08, destructor LAST at 0x80), as seen
// through the car's replay Recorder (lbl_80332F40 forwards every slot to its PhysDriver source).
class VPx {
public:
    virtual void v08(int gear);  // SetMaxGear (not a destructor)
    virtual void v0C(void);
    virtual void v10(u8* car);
    virtual u32 v14(void);
    virtual int v18(int x);
    virtual void v1C(s32 x, s32 y, s32* dx, s32* dy, f32 t);
    virtual int v20(int x);
    virtual void v24(int a);
    virtual void v28(f32 t);  // SetThrottle
    virtual void v2C(void);
    virtual void v30(void);
    virtual void v34(void);
    virtual int v38(void);
    virtual void v3C(u32 a, u32 b, int c, u32 d);
    virtual f32 v40(void);  // PhysDriver::vf40 returns f32 (x87 stack on the PC port)
    virtual void v44(void);
    virtual void v48(void);
    virtual void v4C(void);
    virtual void v50(f32 a, f32 b, f32 c);  // SetRumbleA
    virtual void SetRumbleB(f32 a, f32 b, f32 c);
    virtual void v58(f32 a, f32 b);  // SetRumbleC
    virtual void v5C(void);
    virtual void v60(void);
    virtual void v64(void);
    virtual void v68(void);
    virtual void v6C(void);
    virtual u8* v70(void);
    virtual void v74(void);
    virtual void v78(int a);
    virtual void v7C(void);
#ifdef __MWERKS__
    virtual void v80(int del);
#else
    virtual ~VPx(void);  // PORT: slot 0x80 is the destructor; on the host a virtual destructor takes two slots
#endif
};

f32 lbl_8055A468 = 7.5f;
f32 lbl_8055A46C = 12.5f;

#define kNegOne -1.0f
#define k255 255.0f
#define kTwo 2.0f
#define kNegThree -3.0f
#define kSix 6.0f
#define k65535 65535.0f

#define CMAX(a, b) ((a) > (b) ? (a) : (b))

// A raw pad value mapped from [inLo, inHi] onto [outLo, outHi], clamped (helper name unproven).
static inline f32 PadRange(u32 v, f32 inLo, f32 inHi, f32 outLo, f32 outHi) {
    return LerpRange(inLo, inHi, outLo, outHi, (f32)v);
}
template <class O> static inline void PcScaleTo(O* o, const f32* v, f32 k) { o->x = v[0] * k; o->y = v[1] * k; o->z = v[2] * k; }
template <class O> static inline void PcAddScaled(O* o, const f32* a, const f32* d, f32 k) { o->x = a[0] + d[0] * k; o->y = a[1] + d[1] * k; o->z = a[2] + d[2] * k; }
#include "game/clamp01.h"


class IDriver;
class HybridDriver;
class PlayerDriver;
class Gearbox;
struct Recorder;

extern "C" {
s32 fn_80137C74(void);
int fn_801B89E0(void);
void fn_801B665C(void);
void fn_801B6664(HybridDriver* p);
void SetCarBoostHeld(CarBody* car, int v);
void SwitchActiveDriver(HybridDriver* p, IDriver* next);
void InitPlayerTires(HybridDriver* p);
int fn_801B526C(HybridDriver* p);
int IsPhysicsPaused(void);
void fn_801B6650(CarBody* car);
void ResetPlayerTires(s32 pad);
void fn_801797A8(s32 pad, const char* fmt, ...);
IDriver* GetHybridPlayerDriver(HybridDriver* p);
void fn_801B6660(void);
int IsReplayRecording(void);
void fn_801B6658(void);
int fn_801B6668(void);
void fn_801B6654(void);
void fn_801B664C(void);
s32 fn_801293A4(void);
void GetOrSetOptionFloat(u8* ctx, const char* name, u8* value);
u8* GetPhysStats(void);
s32 GetDeityCarLap(s32 car);
f32 fn_8018AE3C(CarBody* car);
f32 fn_8018AE4C(CarBody* car);
void DebugPrint(const char* fmt, ...);
}

void operator delete(void* p);
void operator delete[](void* p);
void* operator new[](unsigned long n, const char* tag);

extern s32 gPhysicsFrame;

HybridDriver* gHybridDrivers[4];
u8* gReplayPacketBuffers[4];

ModuleTag lbl_8055E508;
u32 lbl_8055E510 = ARGB(0xFF, 0xFF, 0, 0);
u32 lbl_8055E514 = ARGB(0xFF, 0xFF, 0, 0);
s32 gHybridDriverCount;
f32 lbl_8055E51C;
u8 lbl_8055E520;
u8 lbl_8055E521;
u8 lbl_8055E522;
u8 lbl_8055E523;
s32 lbl_8055E524;
u8 lbl_8055E528;
u8 lbl_8055E529;
u8 lbl_8055E52A;
u8 lbl_8055E52B;
u8 lbl_8055E52C;

extern "C" {

}  // extern "C"

class PcGameMode {
public:
    virtual ~PcGameMode(void);  // 0x08 (the arena master GameMode: slot 0 is its destructor)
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
    virtual void vAC(void);
    virtual void vB0(void);
    virtual void vB4(void);
    virtual void vB8(void);
    virtual void vBC(void);
    virtual void vC0(void);
    virtual void vC4(void);
    virtual void vC8(void);
    virtual void vCC(void);
    virtual void vD0(void);
    virtual void vD4(void);
    virtual void vD8(void);
    virtual void vDC(void);
    virtual int vE0(s32 car, bool* out);
    virtual void vE4(void);
    virtual void vE8(void);
    virtual u32 PlayerController(void);  // 0xEC
};

#include "game/springcar.h"

void* operator new(unsigned long n, const char* tag);

/* Class name unproven */
// The replay Recorder's interface: every slot pure, destructor last (0x80). Only playcar builds a Recorder, so the
// table exists only as this unit's dead weak copy (retail's 0x84 zero block after the IDriver copy).
class RecorderIface {
public:
    virtual void SetMaxGear(int gear) = 0;
    virtual f32 Steer(void) = 0;
    virtual f32 Throttle(void) = 0;
    virtual f32 Brake(void) = 0;
    virtual f32 ClutchEngagement(void) = 0;
    virtual f32 vf1C(void) = 0;
    virtual int Gear(void) = 0;
    virtual void SetGear(int v) = 0;
    virtual void SetThrottle(f32 t) = 0;
    virtual int vf2C(void) = 0;
    virtual int vf30(void) = 0;
    virtual int vf34(void) = 0;
    virtual int vf38(void) = 0;
    virtual int vf3C(void) = 0;
    virtual f32 vf40(void) = 0;
    virtual f32 vf44(void) = 0;
    virtual f32 vf48(void) = 0;
    virtual void vf4C(void) = 0;
    virtual void SetRumbleA(f32 a, f32 b, f32 c) = 0;
    virtual void SetRumbleB(f32 strength, f32 turn, f32 coefficient) = 0;
    virtual void SetRumbleC(f32 a, f32 b) = 0;
    virtual u8 vf5C(void) = 0;
    virtual u8 vf60(void) = 0;
    virtual u8 vf64(void) = 0;
    virtual u8 vf68(void) = 0;
    virtual void vf6C(void) = 0;
    virtual void vf70(void) = 0;
    virtual void Buttons(void) = 0;
    virtual void SetRumble(int a) = 0;
    virtual void PushTiltHistory(void) = 0;
    virtual ~RecorderIface(void) = 0;  // pure: the dead copy's last slot is null, so no weak dtor stays referenced
};

inline RecorderIface::~RecorderIface(void) {}

#include "game/idriver.h"
#include "game/nearzero.h"

class FieldSaver;

/* Class name unproven ("Hybrid" new tag) */
// The local player's controller (retail lbl_80333018): forwards to the drivers at +0x8 / +0xC (active one at +0x10).
class HybridDriver : public IDriver {
public:
    HybridDriver(u32 a, u32 b);
    virtual ~HybridDriver(void);
    virtual void Init(void* car_, void* q_);
    virtual void SetCar(void* car_);
    virtual u32 Flags(void);
    virtual int vf18(int x);
    virtual void vf1C(int x, int y, int* outx, int* outy, f32 t);
    virtual int vf20(int x);
    virtual void Connect(void);
    virtual void Stop(void);
    virtual void vf2C(void);
    virtual void vf30(void);
    virtual void vf34(void);
    virtual void vf38(const RVec3* dir, RVec3* b, int kind, u8* other);
    virtual void vf3C(const RVec3* a_, RVec3* b_, int c, u8* d_);
    virtual void vf40(void);
    virtual void vf44(void);
    virtual void v48(void);
    Recorder* rec;          // offset 0x4
    IDriver* ai;            // offset 0x8 (whoever drives when the player does not)
    PlayerDriver* player;   // offset 0xC
    IDriver* active;        // offset 0x10
    DeityBlob* deity;       // offset 0x14
    IdealFollower* ideal;   // offset 0x18
    s32 index;              // offset 0x1C
    CarBody* body;          // offset 0x20
    u8 f24;                 // offset 0x24
    bool f25;               // offset 0x25
    bool f26;               // offset 0x26
    s32 pad;                // offset 0x28
    f32 f2C;                // offset 0x2C
    f32 f30;                // offset 0x30
    // Volatile (form provisional; user-approved 2026-11-17): retail keeps a store that MWCC's post-schedule peephole
    // deletes unless volatile.
    volatile bool f34;      // offset 0x34
    u8 pad35[3];
    u8 f38;                 // offset 0x38
};

// The player's own driver (retail lbl_80332FC4, "PlayerDriver" new tag).
class PlayerDriver : public IDriver {
public:
    PlayerDriver(void);
    virtual ~PlayerDriver(void);
    virtual u32 Flags(void);
    virtual void Init(void* car_, void* q);
    virtual void SetCar(void* car_);
    virtual void Connect(void);
    virtual void Stop(void);
    virtual void vf2C(void);
    virtual void vf30(void);
    virtual void vf38(const RVec3* dir, RVec3* b, int kind, u8* other);
    virtual void vf3C(const RVec3* v, RVec3* imp_, int a_, u8* other_);
    virtual void vf44(void);
    virtual void vf48(void);
    virtual void vf4C(FieldSaver* s);
    virtual void vf50(void);
    bool autoShift;    // offset 0x4
    bool autoClutch;   // offset 0x5
    s32 padIndex;      // offset 0x8
    s32 f0C;           // offset 0xC: the frame of the last vf38
    RVec3 jolt;        // offset 0x10
    f32 joltScale;     // offset 0x1C ("ff_jolt")
    f32 joltHist[4];   // offset 0x20
    s32 f30;           // offset 0x30: 0 without automatic shifting, 3 reversing, 4 driving, 5 and up about to reverse
    CarBody* body;     // offset 0x34
    Gearbox* input;    // offset 0x38
    s32 index;         // offset 0x3C
    f32 f40;           // offset 0x40
};

static inline void SetMode(HybridDriver* p, int on) {
    p->f24 = 1;
    p->f25 = on;
    p->f26 = !p->f25;
}


extern "C" {
PcGameMode* GetGameMode(void);
u32 CreateAIDriver(void);
u32 GetArenaDriverByType(u32);
u32 CreateParkDriver(void);

// Builds the local player's car: driver, hybrid controller and the car itself.
SpringCar* BuildLocalPlayerCar(void) {
    u8* drv;
    u8* hyb;
    RaceOpts* prof = GetPhysicsRaceOpts();
    u32 ctl = GetGameMode()->PlayerController();
    lbl_8055E522 = (prof->type >> 8) & 1;
    if (prof->type == 0x180304) {
        lbl_8055E522 = 0;
    }
    if (!ctl) {
        if (prof->type & 0x100) {
            ctl = CreateAIDriver();
        } else if (prof->type == 0x180201) {
            ctl = GetArenaDriverByType(prof->type);
        } else {
            ctl = CreateParkDriver();
        }
    }
    drv = (u8*)new ("PlayerDriver") PlayerDriver;
    hyb = (u8*)new ("Hybrid") HybridDriver(ctl, (u32)drv);
    return new ("LocalCar (player)") SpringCar((Controller*)hyb);
}

void AllocateReplayBuffers(void) {
    s32 n = fn_80137C74();
    for (int i = 0; i < n; i++) {
        gReplayPacketBuffers[i] = (u8*)operator new[](0x46500, "replaypkt");
    }
    DebugPrint("playcar: allocating %dK for replay", (u32)(n * 0x8CA0) * 8 / 1024);
}

void FreeReplayPktBuffers(void) {
    s32 n = fn_80137C74();
    u8** a = gReplayPacketBuffers;
    for (int i = 0; i < n; i++) {
        delete[] * a;
        *a = 0;
        a++;
    }
}

int IsPlaybackFinished(void) {
    int r = 0;
    if (gPhysicsFrame + 1 >= lbl_8055E524 || fn_801B89E0()) {
        r = 1;
    }
    return r;
}

// Nothing calls this: it only keeps the int-to-float constant in its place in the data. Name unproven.
static f32 TickCountAsFloat(s32 ticks) { return (f32)ticks; }

}  // extern "C"

HybridDriver::HybridDriver(u32 a, u32 b) {
    if (gHybridDriverCount == 0) {
        AllocateReplayBuffers();
    }
    gHybridDrivers[gHybridDriverCount++] = this;
    f38 = 1;
    lbl_8055E520 = 0;
    lbl_8055E523 = 0;
    ai = (IDriver*)a;
    player = (PlayerDriver*)b;
    active = 0;
    rec = 0;
    pad = 0x10000;
    if (!fn_801B6668()) {
        fn_801B664C();
    }
    f32 t = 0.001f * (f32)fn_801293A4();
    f32 v = t - 5.0f;
    lbl_8055A46C = t;
    lbl_8055A468 = 0.5f > v ? 0.5f : v;
}

extern "C" {

}  // extern "C"

extern u8 lbl_8055E528;
int OptProfile(void);

// Replay data source of a car (GetOrCreatePhysDriver); slots 0x5C-0x68 report its setup.
class ReplaySrc {
public:
    virtual void v08(void);
    virtual f32 Throttle(f32 speed);
    virtual f32 v10(void);
    virtual f32 v14(void);
    virtual f32 v18(void);
    virtual f32 v1C(void);
    virtual int Gear(void);
    virtual void v24(void);
    virtual void v28(void);
    virtual BOOL v2C(void);
    virtual BOOL v30(void);
    virtual BOOL v34(void);
    virtual BOOL v38(void);
    virtual BOOL v3C(void);
    virtual void v40(void);
    virtual f32 v44(void);
    virtual f32 v48(void);
    virtual void v4C(void);
    virtual void v50(void);
    virtual void v54(void);
    virtual void v58(void);
    virtual u8 v5C(void);
    virtual u8 v60(void);
    virtual u8 v64(void);
    virtual u8 v68(void);
};

extern "C" {
ReplaySrc* GetOrCreatePhysDriver(s32 id);
DeityBlob* GetDeityCarByIndex(s32 id);
}

// The car's replay recorder (0x24): writes packets into the car's replay buffer.
struct Recorder : public RecorderIface {
    ReplaySrc* src;
    u8* buf;
    s32 pos;
    u8 pad10;
    u8 cfg[4];
    u8 pad15[3];
    u8* start;
    s32 cap;
    s32 id;

    virtual void SetMaxGear(int gear);
    virtual f32 Steer(void);
    virtual f32 Throttle(void);
    virtual f32 Brake(void);
    virtual f32 ClutchEngagement(void);
    virtual f32 vf1C(void);
    virtual int Gear(void);
    virtual void SetGear(int v);
    virtual void SetThrottle(f32 t);
    virtual int vf2C(void);
    virtual int vf30(void);
    virtual int vf34(void);
    virtual int vf38(void);
    virtual int vf3C(void);
    virtual f32 vf40(void);
    virtual f32 vf44(void);
    virtual f32 vf48(void);
    virtual void vf4C(void);
    virtual void SetRumbleA(f32 a, f32 b, f32 c);
    virtual void SetRumbleB(f32 strength, f32 turn, f32 coefficient);
    virtual void SetRumbleC(f32 a, f32 b);
    virtual u8 vf5C(void);
    virtual u8 vf60(void);
    virtual u8 vf64(void);
    virtual u8 vf68(void);
    virtual void vf6C(void);
    virtual void vf70(void);
    virtual void Buttons(void);
    virtual void SetRumble(int a);
    virtual void PushTiltHistory(void);
    virtual ~Recorder(void);

    Recorder(s32 n) {
        id = n;
        fn_80137C74();
        cap = 36000;
        buf = start = gReplayPacketBuffers[n];
        src = GetOrCreatePhysDriver(n);
        pos = 0;
        lbl_8055E524 = 0;
        if (IsReplayRecording()) {
            cfg[0] = src->v5C();
            cfg[1] = src->v64();
            cfg[2] = src->v60();
            cfg[3] = src->v68();
        }
    }
};

extern "C" {
}  // extern "C"

HybridDriver::~HybridDriver(void) {
    if (fn_801B6668()) {
        fn_801B6654();
    }
    if (rec) {
#ifdef __MWERKS__
        ((VPx*)rec)->v80(1);
#else
        delete ((VPx*)rec);  // PORT: the deleting destructor (MWCC's v80(1))
#endif
    }
    rec = 0;
    delete ai;
    ai = 0;
    delete player;
    player = 0;
    if (--gHybridDriverCount == 0) {
        FreeReplayPktBuffers();
    }
}

Recorder::~Recorder(void) {}


extern "C" {

void HybridDriver::Init(void* car_, void* q_) {
    pad = ((CarBody*)car_)->ident.b6C & 3;
    Recorder* r = new ("repl_di") Recorder(pad);
    rec = r;
    player->input = (Gearbox*)r;
    f25 = S32(q_, 0x5C) == 0;
    f26 = S32(q_, 0x5C) != 0;
    body = (CarBody*)car_;
    index = ((CarBody*)car_)->index;
    deity = GetDeityCarByIndex(index);
    ideal = deity->Ideal();
    ai->Init(car_, q_);
    player->Init(car_, q_);
    if (OptProfile()) {
        lbl_8055E528 = 1;
    }
}

void HybridDriver::SetCar(void* car_) {
    CarBody* car = (CarBody*)car_;
    body = car;
    index = car->index;
    ai->SetCar(car);
    player->SetCar(car);
}

u32 HybridDriver::Flags(void) {
    if (!fn_801B526C(this)) {
        if (rec && IsPhysicsPaused()) {
            ((VPx*)rec)->v78(0);
        }
        if (active) {
            u32 f = active->Flags();
            if (!f34) {
                f |= 0x10;
            }
            if (lbl_8055E521) {
                f |= 0x100;
            }
            return f;
        }
        return 4;
    }
    return 0;
}

void Recorder::SetRumble(int a) {
    ((VPx*)src)->v78(a); }

void HybridDriver::Connect(void) {
    SwitchActiveDriver(this, 0);
    fn_801B6650(body);
    IDriver* cur = GetHybridPlayerDriver(this);
    if (cur != ai) {
        SwitchActiveDriver(this, ai);
    } else {
        SwitchActiveDriver(this, player);
    }
    SwitchActiveDriver(this, cur);
    if (f38) {
        f38 = 0;
        ResetPlayerTires(pad);
    }
    vf30();
}

void HybridDriver::Stop(void) {
    SwitchActiveDriver(this, 0); }

// Modes 0 and 1 (meaning not known yet) are compared as an enum.
enum PlayMode { PLAY_MODE_0, PLAY_MODE_1 };

int fn_80190368(int x) {
    int r = 0;
    if ((PlayMode)x == PLAY_MODE_1 || (PlayMode)x == PLAY_MODE_0) {
        r = 1;
    }
    return r;
}

}  // extern "C"

// One recorded replay frame (8 bytes).
struct ReplayPkt {
    u16 throttle;
    u8 v10;
    u8 v14;
    u8 v44;
    u8 v48;
    u8 v18 : 4;
    u8 v1C : 4;
    u8 gear : 3;
    u8 v34 : 1;
    u8 v38 : 1;
    u8 v3C : 1;
    u8 v2C : 1;
    u8 v30 : 1;
};

extern "C" u32 GetRecorderPacket(u8* p);

static inline ReplayPkt* CurPkt(Recorder* r) { return (ReplayPkt*)GetRecorderPacket((u8*)r); }
static inline void SetThrottle(Recorder* r, int v) { CurPkt(r)->throttle = v; }
static inline void SetV10(Recorder* r, int v) { CurPkt(r)->v10 = v; }
static inline void SetV14(Recorder* r, int v) { CurPkt(r)->v14 = v; }
static inline void SetV18(Recorder* r, int v) { CurPkt(r)->v18 = v; }
static inline void SetV1C(Recorder* r, int v) { CurPkt(r)->v1C = v; }
static inline void SetGear(Recorder* r, u8 v) { CurPkt(r)->gear = v; }
static inline void SetV34(Recorder* r, u8 v) { CurPkt(r)->v34 = v; }
static inline void SetV38(Recorder* r, u8 v) { CurPkt(r)->v38 = v; }
static inline void SetV3C(Recorder* r, u8 v) { CurPkt(r)->v3C = v; }
static inline void SetV2C(Recorder* r, u8 v) { CurPkt(r)->v2C = v; }
static inline void SetV30(Recorder* r, u8 v) { CurPkt(r)->v30 = v; }
static inline void SetV44(Recorder* r, int v) { CurPkt(r)->v44 = v; }
static inline void SetV48(Recorder* r, int v) { CurPkt(r)->v48 = v; }

extern f32 gPhysicsTime;  // race time
extern u8 lbl_8055E529;
extern f32 __float_epsilon[];  // FLT_EPSILON
BOOL OptPaTest(void);

extern "C" {
u32 GetRecorderPacket(u8* p);
int QuantizeTo16Bits(f32 x, f32 lo, f32 hi);
int ConvertRangeToByte(f32 x, f32 lo, f32 hi);
int QuantizeTo4Bits(f32 x, f32 lo, f32 hi);
int IsReplayPlaying(void);
void PausePhysics(void);
void SetPhysicsFrame(s32 frame);
int fn_801B851C(s32 car);
int IsPlayerActive(s32 car);
int fn_802B02C8(RVec3* p);
int fn_801796C4(void);
void fn_801B86A4(s32 car);


void HybridDriver::v48(void) {
    DState* info = deity->State();
    f32 now = gPhysicsTime;
    Recorder* rec = this->rec;
    f32 speed = ((RaceCarRec*)body)->Speed();
    s32 frame = gPhysicsFrame;
    if (frame >= rec->cap) {
        frame = rec->cap - 1;
    }
    rec->buf = rec->start + frame * 8;
    if (IsReplayRecording()) {
        if (frame >= rec->pos) {
            lbl_8055E524 = rec->pos = frame + 1;
        }
        SetThrottle(rec, QuantizeTo16Bits(rec->src->Throttle(speed), kNegThree, 3.0f));
        SetV14(rec, ConvertRangeToByte(rec->src->v14(), 0.0f, 1.0f));
        SetV10(rec, ConvertRangeToByte(rec->src->v10(), 0.0f, 1.0f));
        SetV18(rec, QuantizeTo4Bits(rec->src->v18(), 0.0f, 1.0f));
        SetV1C(rec, QuantizeTo4Bits(rec->src->v1C(), 0.0f, 1.0f));
        SetGear(rec, rec->src->Gear() + 1);
        SetV34(rec, rec->src->v34());
        SetV38(rec, rec->src->v38());
        SetV3C(rec, rec->src->v3C());
        SetV2C(rec, rec->src->v2C());
        SetV30(rec, rec->src->v30());
        SetV44(rec, ConvertRangeToByte(rec->src->v44(), kNegOne, 1.0f));
        SetV48(rec, ConvertRangeToByte(rec->src->v48(), kNegOne, 1.0f));
    }
    if (IsReplayPlaying() && frame >= rec->pos - 1) {
        PausePhysics();
        SetPhysicsFrame(gPhysicsFrame);
    }
    ((VPx*)this->rec)->v74();
    if (body->airborne) {
        ((VPx*)this->rec)->v7C();
    }
    if (!lbl_8055E529) {
        bool late = gPhysicsTime - body->f26D8 < 0.4f;
        if (info->mode == 3 || lbl_8055E528 || OptPaTest() || late) {
            SwitchActiveDriver(this, ai);
        } else if (f25) {
            if (!f26) {
                SwitchActiveDriver(this, player);
            } else {
                SwitchActiveDriver(this, ai);
            }
        } else if (info->mode == 1) {
            SwitchActiveDriver(this, ai);
        } else if (!fn_801B851C(index) || IsPlayerActive(index)) {
            SwitchActiveDriver(this, ai);
        } else {
            SwitchActiveDriver(this, player);
        }
    } else {
        SwitchActiveDriver(this, player);
    }
    if (active == player) {
        player->vf48();
    } else {
        ((VPx*)this->rec)->v78(0);
    }
    int landed = 0;
    if (((VPx*)this->rec)->v38()) {
        if (!f24) {
            landed = 1;
        }
        f24 = 1;
    } else {
        f24 = 0;
    }
    bool off = false;
    if (GetGameMode()->vE0(index, &off)) {
        if ((f34 = !off)) {
            f2C = CMAX(f2C, now);
        }
    } else {
        CarBody* car = body;
        f32 dist = car->src->Ideal()->travel;
        f32 moved = dist - f30;
        int stopped;
        int lap = (body->src->State()->flags >> 2) & 1;
        car = body;
        stopped = NearZero(car->f2690);
        if (stopped) {
            stopped = now - car->f26D8 >= 5.0f;
        }
        if (lap && stopped) {
            f34 = 0;
        } else if (moved > kSix * Mph(40.0f) || moved < -500.0f || !stopped || !fn_802B02C8(&car->mtx.pos)) {
            f30 = dist;
            f2C = CMAX(f2C, now);
            f34 = 1;
        } else if (now - f2C > kSix) {
            f34 = 0;
            f2C = 1.0f + (now - kSix);
            f30 = Mph(40.0f) + (dist - kSix * Mph(40.0f));
        }
    }
    if (fn_801796C4() || !lbl_8055E522) {
        f2C = now;
        f34 = 1;
    }
    if (!f34 && landed) {
        f34 = 1;
        f2C = CMAX(f2C, now);
        fn_801B86A4(index);
    }
    if (!f26) {
        IdealPoint* seg = ideal->il.seg;
        if ((seg ? seg->type : 3) == 0) {
            f26 = 1;
            ideal->il.mode = 0;
        }
    }
    if (active == player && lbl_8055E523 && !lbl_8055E520) {
        int off = 0;
        for (int i = 0; i < 4; i++) {
            if (!fn_80190368(body->wheels[i].groundH)) {
                off = 1;
            }
        }
        if (off) {
            lbl_8055E520 = 1;
            fn_801797A8(pad, "\x01" "Don't leave the road!");
        }
    }
}

int Recorder::vf34(void) {
    return PF(buf)->b4 != 0; }

f32 Recorder::Throttle(void) {
    return PadRange(buf[2], 0.0f, 255.0f, 0.0f, 1.0f);
}

f32 Recorder::Brake(void) {
    return PadRange(buf[3], 0.0f, 255.0f, 0.0f, 1.0f);
}

int Recorder::vf38(void) {
    return PF(buf)->b3 != 0; }

void Recorder::PushTiltHistory(void) {
    ((VPx*)src)->v7C(); }

void Recorder::Buttons(void) {
    ((VPx*)src)->v74(); }

int QuantizeTo4Bits(f32 x, f32 lo, f32 hi) { return ((int)(0.5f + LerpRange(lo, hi, 0.0f, 255.0f, x)) >> 4) & 0xF; }

int ConvertRangeToByte(f32 x, f32 lo, f32 hi) { return (int)(0.5f + LerpRange(lo, hi, 0.0f, 255.0f, x)); }

int QuantizeTo16Bits(f32 x, f32 lo, f32 hi) { return (int)(0.5f + LerpRange(lo, hi, 0.0f, 65535.0f, x)); }

u32 GetRecorderPacket(u8* p) { return U32(p, 0x8); }

void fn_80190E08(void) {
    HybridDriver** a = gHybridDrivers;
    for (int i = 0; i < gHybridDriverCount; i++) {
        (*a)->v48();
        a++;
    }
}

void fn_80190E6C(void) { fn_80190E08(); }

void HybridDriver::vf2C(void) {
    IDriver* o = active;
    if (o) {
        o->vf2C();
    }
    fn_801B665C();
}

void HybridDriver::vf30(void) {
    SetMode(this, 0);
    lbl_8055E520 = 0;
    Recorder* o = rec;
    if (IsReplayRecording()) {
        o->pos = 0;
        lbl_8055E524 = 0;
    }
    o->buf = o->start;
    ai->vf30();
    player->vf30();
    SwitchActiveDriver(this, 0);
    SwitchActiveDriver(this, GetHybridPlayerDriver(this));
    fn_801B6658();
    f34 = 0;
    f30 = 0.0f;
    f34 = 1;
    f2C = 10.0f;
}

void HybridDriver::vf34(void) {
    InitPlayerTires(this); }

void HybridDriver::vf38(const RVec3* dir, RVec3* b, int kind, u8* other) {
    active->vf38(dir, b, kind, other); }

void HybridDriver::vf3C(const RVec3* a_, RVec3* b_, int c, u8* d_) {
    if (!active) {
        return;
    }
    if (active == player && lbl_8055E523 && !lbl_8055E520 && c != 1) {
        lbl_8055E520 = 1;
        fn_801797A8(pad, "Hit object!");
    }
    active->vf3C(a_, b_, c, d_);
}

void HybridDriver::vf40(void) {
    fn_801B6664(this); }

void HybridDriver::vf44(void) {
    IDriver* o = active;
    if (o) {
        o->vf44();
    }
}

// Makes `next` the active driver (offset 0x10): the old one stops, the new one connects.
void SwitchActiveDriver(HybridDriver* p, IDriver* next) {
    IDriver* cur = p->active;
    if (next != cur) {
        if (cur) {
            cur->Stop();
        }
        p->active = next;
        if (next) {
            next->Connect();
        }
    }
}

IDriver* GetHybridPlayerDriver(HybridDriver* p) { return p->player; }

int HybridDriver::vf18(int x) {
    int a = player->vf18(x);
    return a + ai->vf18(x + a);
}

void HybridDriver::vf1C(int x, int y, int* outx, int* outy, f32 t) {
    int ax;
    int ay;
    int bx;
    int by;
    player->vf1C(x, y, &ax, &ay, t);
    ai->vf1C(x + ax, y + ay, &bx, &by, t);
    *outx = ax + bx;
    *outy = ay + by;
    fn_801B6660();
    body->f260C = 0;
}

int HybridDriver::vf20(int x) {
    int a = x + player->vf20(x);
    a = a + ai->vf20(a);
    return a - x;
}

PlayerDriver::PlayerDriver(void) {
    body = 0;
    input = 0;
    padIndex = -1;
}

// Transmission interface at +0x38 of the shifter.
class Gearbox {
public:
    virtual void SetMaxGear(int g); // 0x08
    virtual f32 Steer(f32 speed);   // 0x0C
    virtual f32 Throttle(void);     // 0x10
    virtual f32 Speed(void);        // 0x14: brake
    virtual f32 ClutchEngagement(void);  // 0x18: 1 = pedal up
    virtual f32 EBrake(void);       // 0x1C
    virtual int Gear(void);         // 0x20
    virtual void SetGear(int g);
    virtual void SetRatio(f32 r);
    virtual int Busy(void);
    virtual u8 v30(void);
    virtual int v34(void);
    virtual void v38(void);
    virtual int v3C(void);
    virtual f32 v40(void);  // PhysDriver::vf40 returns f32 (x87 stack on the PC port)
    virtual f32 v44(void);
    virtual f32 v48(void);
    virtual u8 v4C(void);
    virtual void v50(f32 a, f32 b, f32 c);
    virtual void SetRumbleB(f32 a, f32 b, f32 c);
    virtual void v58(f32 a, f32 b);
    virtual void v5C(void);
    virtual void v60(void);
    virtual int v64(void);
    virtual u8 Kind(void);
    virtual int ParamSection(void);
    virtual void v70(void);
    virtual void v74(void);
    virtual void v78(int on);
};

extern u32 lbl_8055D430;
int SyncOptionBool(int section, const char* name, bool* v);
int GetCarGear(CarBody* body);

static inline BOOL OptHardcore(void) { return (lbl_8055D430 & 1) && (lbl_8055D430 & 4); }

void PlayerDriver::Connect(void) {
    Gearbox* gb = input;
    body->f2680 = gb->Kind();
    body->f267C = 0;
    body->f5F0 = 1.0f;
    bool shift = true;
    autoShift = shift;
    SyncOptionBool(input->ParamSection(), "auto_shifting", &autoShift);
    autoClutch = true;
    SyncOptionBool(input->ParamSection(), "auto_clutch", &autoClutch);
    if (autoShift) {
        autoClutch = true;
    }
    if (!autoShift) {
        shift = false;
    }
    int mode = 0;
    if (shift) {
        mode = 4;
    }
    f30 = mode;
    bool stability = true;
    bool braking = true;
    bool hardcore = false;
    SyncOptionBool(input->ParamSection(), "arc_stability_help", &stability);
    SyncOptionBool(input->ParamSection(), "arcade_braking_help", &braking);
    SyncOptionBool(input->ParamSection(), "hardcore_mode", &hardcore);
    if (OptHardcore()) {
        hardcore = true;
    }
    if (hardcore) {
        stability = false;
        braking = false;
    }
    input->SetGear(GetCarGear(body));
    input->SetRatio(body->f25F4);
    padIndex = ((Recorder*)input)->id;
    jolt.x = 0.0f;
    jolt.y = 0.0f;
    jolt.z = 0.0f;
    memset(joltHist, 0, 0x10);
}

void Recorder::SetThrottle(f32 t) {
    ((VPx*)src)->v28(t); }

void Recorder::SetGear(int v) {
    ((VPx*)src)->v24(v);
    PF(buf)->lvl = v + 1;
}

void Recorder::vf6C(void) {
    ((VPx*)src)->v6C(); }

u8 Recorder::vf68(void) {
    return cfg[3]; }

void PlayerDriver::Stop(void) {
    body->f2680 = 0;
    SetCarBoostHeld(body, 0);
    body->f260E = 0;
    ((VPx*)input)->v78(0);
    body->f260C = 0;
    padIndex = -1;
}

void PlayerDriver::Init(void* car_, void* q) {
    CarBody* car = (CarBody*)car_;
    body = car;
    index = car->index;
    Connect();
    jolt.x = 0.0f;
    jolt.y = 0.0f;
    jolt.z = 0.0f;
    memset(joltHist, 0, 0x10);
    joltScale = 1.0f;
    GetOrSetOptionFloat(((VPx*)input)->v70(), "ff_jolt", (u8*)&joltScale);
}

void Recorder::vf70(void) {
    ((VPx*)src)->v70(); }

void PlayerDriver::SetCar(void* car_) {
    CarBody* car = (CarBody*)car_;
    body = car;
    index = car->index;
}

PlayerDriver::~PlayerDriver(void) {
    input = 0;
}

void PlayerDriver::vf30(void) {
    ((VPx*)input)->v24(0);
    if (f30) {
        f30 = 4;
    }
    f0C = -1;
    f40 = 0.0f;
}

// Per-player tires (gPlayerTires).
struct PartXf {
    f32 pos[3];  // offset 0x0
    f32 scl[3];  // offset 0xC
    f32 a;       // offset 0x18
    f32 b;       // offset 0x1C
};

struct PlayerRec {
    char name[0x20];   // offset 0x0
    PartXf parts[4];   // offset 0x20
};

extern PlayerRec gPlayerTires[];
char* strcpy(char* d, const char* s);

static inline void ResetPart(PartXf* x) {
    x->pos[0] = x->pos[1] = x->pos[2] = 0.0f;
    x->scl[0] = x->scl[1] = x->scl[2] = 1.0f;
    x->a = 1.0f;
    x->b = 1.0f;
}

void InitPlayerTires(HybridDriver* p) {
    strcpy(gPlayerTires[p->pad].name, p->body->ident.model);
    for (int i = 0; i < 4; i++) {
        ResetPart(&gPlayerTires[p->pad].parts[i]);
    }
}

}  // extern "C"

// One saved option: where it lives, its size and its key.
struct SaveField {
    void* data;        // offset 0x0
    s32 size;          // offset 0x4
    const char* name;  // offset 0x8
};

class FieldSaver {
public:
    virtual void Save(SaveField* fields);  // 0x08
};

extern "C" {
int GetCarGear(CarBody* body);

void PlayerDriver::vf4C(FieldSaver* s) {
    SaveField f[3] = {
        {&autoShift, 1, "auto_shifting"},
        {&autoClutch, 1, "auto_clutch"},
        {0, 0, 0},
    };
    ((VPx*)input)->v24(GetCarGear(body));
    s->Save(f);
}

void fn_80191928(PlayerDriver* p) {
    if (p->f30 == 0) {
        return;
    }
    CarBody* body = p->body;
    if (body->airTime > 1.0f) {
        p->f30 = 4;
        return;
    }
    f32 speed = p->input->Speed();
    int busy = p->input->Busy();
    bool moving = speed > 0.1f;
    body = p->body;
    f32 d = PSVECDotProduct((Vec*)&body->mtx.rot.z, (Vec*)&body->vel);
    int steady;
    if (p->f30 == 4) {
        steady = moving && d < Mph(2.0f);
    } else {
        steady = moving && d < Mph(6.0f);
    }
    if (!steady || busy) {
        p->f30 = 4;
    } else if (p->f30 == 4) {
        p->f30 = 5;
    } else if (p->f30 >= 5) {
        if (++p->f30 - 5 == 29) {
            p->f30 = 3;
        }
        if (d < -Mph(3.0f)) {
            p->f30 = 3;
        }
    }
}

int Recorder::vf2C(void) {
    return PF(buf)->b1 != 0; }

}  // extern "C"

// A rumble/force-feedback channel (FindAssocEntry).
class Rumble {
public:
    virtual void Play(CarBody* car, void* msg);  // 0x08
};

struct RumbleMsg {
    u8 kind;
    u8 pad;
};

extern Proxer* gProxerPtr;
extern u8 lbl_8055E52A;
extern u8 lbl_8055E52B;
extern u8 lbl_8055E52C;
extern f32 gPhysicsTime;  // race time
extern f32 __float_epsilon[];  // FLT_EPSILON

extern "C" {
f32* fn_8018AE5C(CarBody* car);
int GetCarGearCount(CarBody* car);
void SetCarSteering(CarBody* car, f32 v);
void SetCarThrottle(CarBody* car, f32 v);
void SetCarBrake(CarBody* car, f32 v);
void fn_8018ADC4(CarBody* car, f32 v);
void SetCarHandbrake(CarBody* car, f32 v);
void RequestCarGear(CarBody* car, int v);
void fn_8018ADEC(CarBody* car);
void SetCarPitchInput(CarBody* car, f32 v);
void SetCarRollInput(CarBody* car, f32 v);
f32 fn_8018AE54(CarBody* car);
int fn_801796B4(void);
Rumble* FindAssocEntry(s32 car, int a);
double fmod(double x, double y);
double sin(double x);
double cos(double x);

static inline f32 VDot(const void* a, const void* b) { return PSVECDotProduct((const Vec*)a, (const Vec*)b); }
static inline f32 VMag(const void* v) { return PSVECMag((const Vec*)v); }
static inline BOOL OptRumble(void) { return (lbl_8055D430 & 1) && (lbl_8055D430 & 8); }

// The player driver's frame: reads the controller into steering, throttle, brake and clutch, applies the
// arcade assists (in-air pitch and roll control, a nose-down push while boosting) and the replay/rumble hooks,
// then works out the force-feedback wobble from the wheels and the car's spin.

/* Helper name unproven */
static inline void SpinXform(f32* out, const f32* in, const f32* m) {
    if (out == in) {
        f32 x = Dot3(in[0], m[0], in[1], m[3], in[2], m[6]);
        f32 y = Dot3(in[0], m[1], in[1], m[4], in[2], m[7]);
        f32 z = Dot3(in[0], m[2], in[1], m[5], in[2], m[8]);
        out[0] = x;
        out[1] = y;
        out[2] = z;
    } else {
        out[0] = Dot3(in[0], m[0], in[1], m[3], in[2], m[6]);
        out[1] = Dot3(in[0], m[1], in[1], m[4], in[2], m[7]);
        out[2] = Dot3(in[0], m[2], in[1], m[5], in[2], m[8]);
    }
}
/* PROVISIONAL (game/buildquery.h, FACTS 2026-11-17 02:20 and 13:40). Between the lean read and the first vector
   statement of the nose-down push retail had a test that only the back end folds, after its first scheduling pass:
   the lean read is scheduled in a block of its own, air is still live there, and air takes f28 instead of sharing
   lean's f30 (every saved FPR after it follows). 1100/1100, same opcodes as retail. What the original tested is
   unknown. Native proof: handoff/dossier/native_lane/playcar_vf48.md. */
/* Helper name unproven: the nose-down push while boosting, as its own inline. Retail colours `lean` second of all
   saved FPRs (f30, before dir): an inline's objects number above the caller's locals, and lean is the first one
   declared here. The -3000 * air factor is written in each product: retail's factor is a code-generation temporary
   (f2), not a named value. Open: retail also keeps `air` alive up to the lean load (native replay, see
   handoff/dossier/native_lane/playcar_vf48.md). */
static inline void NoseDown(PlayerDriver* p, f32 air, f32 fwd, RVec3& f, RVec3& at2) {
    // Coefficient name unproven: this named scale preserves retail's first-pass load order.
    f32 forceScale = -3000.0f;
    f32 lean;
    f32 q;
    CarBody* c3;
    c3 = p->body;
    lean = c3->steerAmount;
    BuildKind build = BuildMode();
    if (build == kBuildRetail) {
        PcAddScaled(&f, &c3->mtx.rot.z.x, &c3->mtx.rot.y.x, 0.0f);
        f32 b;
        f.x *= forceScale * air;
        f.y *= forceScale * air;
        f.z *= forceScale * air;
        b = p->input->Speed();
        q = lean * lean;
        f.x *= b;
        f.y *= b;
        f.z *= b;
        q = 1.0f - q;
        f.x *= q;
        f.y *= q;
        f.z *= q;
        PcAddScaled(&at2, &c3->mtx.pos.x, &c3->mtx.rot.z.x, -2.0f);
        if (fwd > -Mph(8.0f)) {
            p->body->AddForceAt(f, at2);
        }
    }
}
// Helper name unproven: a by-value double parameter owns the wheel-sample abs result;
// narrowing its return preserves retail's FRSP temporaries in the real four-sample loop.
static inline f32 NarrowSample(f64 absolute) { return absolute; }
void PlayerDriver::vf48(void) {
    RVec3 rx;
    f32 cl;
    RVec3 at;
    int i;
    RVec3 f;
    f32 dir;
    f32 c;
    RVec3 at2;
    f32 grip;
    f32 spin[9];
    f32 side;
    f32 st;
    f32 air;
    f32 sn;
    f32 s;
    CarBody* car;
    RVec3 f2;
    f32 wob;
    f32 ax;
    f32 ay;
    f32 az;
    RVec3 w;
    f32 lim;
    f32 ib;
    RVec3 u;
    int hold;
    f32 yaw;
    fn_80191928(this);
    f32 fwd;
    f32 ia[2];
    lbl_8055E51C = VMag(fn_8018AE5C(body));
    f32 ic;
    car = body;
    f32 rough;
    fwd = VDot(&car->vel, &car->mtx.rot.z);
    f32 sp;
    f32 ga;
    f32 engaged = input->v64() ? 1.0f : 0.0f;
    f32 sum;
    if (!((GetPhysicsRaceOpts()->flags & 2))) {
        dir = 1.0f;
    } else {
        dir = kNegOne;
    }
    input->SetMaxGear(GetCarGearCount(body));
    gProxerPtr->SortCar(index);
    car = body;
    sp = AbsD(VDot(&car->vel, &car->mtx.rot.z));
    f32 mag;
    CarBody* c4;
    f32 initialSteer = 0.0f;
    st = input->Steer(sp);
    SetCarSteering(body, dir * (initialSteer + st));
    if (input->EBrake() < 0.25f) {
        SetCarThrottle(body, input->Throttle());
    } else {
        SetCarThrottle(body, 0.0f);
    }
    body->f260E = input->v30();
    if (GetPhysicsRaceOpts()->type & 0x20000) {
        air = 1.0f;
    } else {
        air = 0.5f;
    }
    if (gPhysicsFrame - f0C > 10 && (car = body)->f25F4 > 0.9f && fwd < Mph(10.0f) &&
        car->airborne >= 3 && !lbl_8055E52A) {
        f32 roll;
        f32 boost;
        f32 m;
        PcAddScaled(&rx, &car->mtx.rot.z.x, &car->mtx.rot.y.x, 0.0f);
        f32 g;
        f32 steer;
        f32 k;
        steer = MaxF(MinF(1.0f, body->steerAmount), kNegOne);
        CarBody* c2;
        c2 = body;
        boost = MinF(1.0f, (c2->speed - Mph(4.0f)) / Mph(8.0f));
        boost = MaxF(boost, 0.0f);
        f32 low;
        f32 high;
        high = 1.0f;
        low = 0.0f;
        f32 range = high - low;
        f32 pr = steer * -c2->avel.y;
        roll = MaxF(MinF(1.0f, pr * -20.0f), 0.0f);
        k = 1.0f - (range * roll) * (steer * steer);
        rx.x *= k;
        rx.y *= k;
        f32 slow;
        rx.z *= k;
        slow = MaxF(MinF(1.0f, 1.0f - body->speed / Mph(40.0f)), 0.0f);
        g = slow * (-0.1f * (steer * FAbs(steer)));
        rx.x += car->mtx.rot.x.x * g;
        rx.y = rx.y + car->mtx.rot.x.y * g;
        rx.z = rx.z + car->mtx.rot.x.z * g;
        f32 tr = body->f25F8;
        m = 30000.0f * air * tr;
        rx.x *= m;
        rx.y *= m;
        rx.z *= m;
        PcAddScaled(&at, &car->mtx.pos.x, &car->mtx.rot.z.x, -2.0f);
        if (GetCarGear(body) < 0) {
            if ((f32)__fabs(fwd) < Mph(10.0f)) {
                rx.x *= kNegOne;
                rx.y *= kNegOne;
                rx.z *= kNegOne;
            } else {
                rx.x *= 0.0f;
                rx.y *= 0.0f;
                rx.z *= 0.0f;
            }
        }
        body->AddForceAt(rx, at);
    }
    if (body->airborne >= 3 && input->Speed() > 0.1f) {
        NoseDown(this, air, fwd, f, at2);
    }
    if (f30 != 3) {
        SetCarBrake(body, input->Speed());
    } else {
        SetCarBrake(body, 0.0f);
    }
    SetCarHandbrake(body, input->EBrake());
    SetCarPitchInput(body, input->v44());
    SetCarRollInput(body, dir * input->v48());
    cl = input->ClutchEngagement();
    if (input->v34() || f30 == 3) {
        RequestCarGear(body, -1);
        car = body;
        if (VDot(&car->vel, &car->mtx.rot.z) < Mph(15.0f) ||
            input->Throttle() > 0.6f) {
            SetCarThrottle(body, MaxF(1.0f, input->Throttle()));
        } else {
            SetCarBrake(body, 1.0f);
            cl = 0.0f;
            if (body->engineRpm < 3500.0f) {
                SetCarThrottle(body, MaxF(1.0f, input->Throttle()));
            }
        }
    } else if (autoShift) {
        if (body->f25CC > 0.0f || GetCarGear(body) > 0 ||
            input->Throttle() > 0.5f) {
            fn_8018ADEC(body);
        }
    } else {
        RequestCarGear(body, input->Gear());
        input->SetGear(GetCarGear(body));
    }
    c = 1.0f - input->EBrake();
    fn_8018ADC4(body, MaxF(cl, c));
    if (lbl_8055E52B && input->v3C()) {
        int calm;
        calm = (f32)__fabs(body->f2690) <= __float_epsilon[0];
        if (!lbl_8055E52C && (lbl_8055E52B || calm)) {
            fn_801B86A4(index);
        }
        lbl_8055E52C = 1;
    } else {
        lbl_8055E52C = 0;
    }
    hold = input->Busy();
    if (fn_801796B4() || fn_801796C4()) {
        SetCarBrake(body, 1.0f);
        SetCarThrottle(body, 0.0f);
        SetCarSteering(body, 0.0f);
        if (!autoShift) {
            RequestCarGear(body, 0);
            input->SetGear(0);
        }
        SetCarBoostHeld(body, 0);
    } else {
        SetCarBoostHeld(body, hold);
        if (OptRumble()) {
            Rumble* r;
            r = FindAssocEntry(index, 0);
            if (r) {
                RumbleMsg msg = {0};
                msg.kind = input->Busy();
                if (!body->src->State()->impaired) {
                    r->Play(body, &msg);
                }
            }
        }
    }
    if (body->src->State()->impaired) {
        SetCarBrake(body, 1.0f);
        SetCarThrottle(body, 0.0f);
        SetCarSteering(body, 0.0f);
    }
    yaw = -VDot(&jolt, &body->mtx);
    side = (f32)__fabs(VDot(&jolt, &body->mtx.rot.z));
    if (yaw < 0.0f) {
        s = kNegOne;
    } else {
        s = 1.0f;
    }
    sum = 0.0f;
    mag = 0.0f;
    joltHist[gPhysicsFrame % 4] = (yaw + s * (0.4f * side)) * 0.1f;
    for (i = 0; i < 4; i++) {
        f32 h;
        h = joltHist[i];
        sum = sum + h;
        mag = mag + NarrowSample(__fabs(h));
    }
    wob = (sum > 0.0f ? 1.0f : kNegOne) * mag;
    CarBody* c5;
    int odd;
    f32 gb;
    wob *= joltScale;
    wob *= 0.009f;
    c4 = body;
    f32 gr = c4->wheels[3].comp;
    f32 gl = c4->wheels[2].comp;
    grip = gl + gr;
    rough = VMag(&c4->push);
    lim = MinF(1.0f, Mul(10.0f, body->stallTime));
    ga = 0.033000004f * rough + lim;
    f40 = 0.8f * f40 + 0.0039600004f * rough;
    gb = f40 + 0.2f * MaxF(MinF(1.0f, grip), 0.0f);
    fn_8018AE54(body);
    odd = (gPhysicsFrame >> 1) & 1;
    if (!fn_801796B4() && IsReplayRecording() && !fn_801796C4() &&
        NearZero(body->f2690)) {
        const f32* v;
        f32 buzz;
        f32 str;
        f32 airt;
        c5 = body;
        fmod(gPhysicsTime, 1.0);
        buzz = (0.25f * ga + 0.25f * gb) * (odd ? kNegOne : 1.0f);
        input->v50(0.0f, fn_8018AE4C(c5) * 0.25f, wob + buzz);
        f32 turn;
        c5 = body;
        str = 1.0f;
        str *= MaxF(MinF(1.0f, c5->speed / Mph(10.0f)), 0.0f);
        PcScaleTo(&w, &c5->avel.x, -0.05f);
        /* The spin vector's length reuses mag (the wobble sum above is finished): a second lifetime of a reused
           variable is numbered above every named local, which is where retail colours it (f24, obtained before
           cl / grip / yaw / initialSteer take it). */
        mag = VMag(&w);
        f32 slip;
        if (mag > 0.0001f) {
            f32 inv;
            inv = 1.0f / mag;
            f32 t;
            f32 yDiag;
            f32 zDiag;
            f32 xx;
            f32 yy;
            f32 zz;
            f32 cs;
            ax = inv * w.x;
            ay = inv * w.y;
            az = inv * w.z;
            sn = sin(mag);
            cs = cos(mag);
            /* The axis-angle rows in rigid's exact form (0fccfbd8b): squares named, t*ax and t*ay written in each
               entry, the y and z diagonals computed into named locals ahead of their rows. The rows still go
               through AxisRow: binding spin's elements by reference is what makes spin a referenced object, so
               SpinXform's matrix reads become parameter objects (loaded before the vector reads, as in retail). */
            xx = ax * ax;
            yy = ay * ay;
            zz = az * az;
            t = 1.0f - cs;
            AxisRow(spin[0], spin[1], spin[2], cs + t * xx, ay * (t * ax) + sn * az, az * (t * ax) - sn * ay);
            yDiag = cs + t * yy;
            AxisRow(spin[3], spin[4], spin[5], ay * (t * ax) - sn * az, yDiag, az * (t * ay) + sn * ax);
            zDiag = cs + t * zz;
            AxisRow(spin[6], spin[7], spin[8], az * (t * ax) + sn * ay, az * (t * ay) - sn * ax, zDiag);
        } else {
            spin[0] = 1.0f;
            spin[1] = 0.0f;
            spin[2] = 0.0f;
            spin[3] = 0.0f;
            spin[4] = 1.0f;
            spin[5] = 0.0f;
            spin[6] = 0.0f;
            spin[7] = 0.0f;
            spin[8] = 1.0f;
        }
        f32 sl;
        f32 ref;
        v = &body->mtx.rot.x.x;
        CarBody* c6;
        SpinXform(&u.x, v, spin);
        f32 sr2 = c5->wheels[1].comp;
        f32 sl2 = c5->wheels[0].comp;
        slip = MaxF(0.0f, 1.0f - 0.5f * (sl2 + sr2));
        str *= slip;
        ref = 0.1f;
        ref = MaxF(ref, body->speed);
        turn = VDot(&body->vel, &u) / ref;
        turn = MaxF(MinF(0.9f, 10.0f * turn), -0.9f);
        c6 = body;
        sl = MaxF(MinF(1.0f, (f32)__fabs(c6->steerAmount) / 0.25f), 0.0f);
        turn *= sl;
        f32 coefficient = 0.9f;
        airt = MaxF(c6->wheels[0].slip, 0.0f) + MaxF(c6->wheels[1].slip, 0.0f);
        str *= MinF(1.0f / In(2.0f) * airt, 1.0f);
        input->SetRumbleB(str, turn, coefficient);
        input->v58(ga, gb);
        input->v78(1);
    } else {
        input->v78(0);
    }
    input->v40();
    body->f260C = input->v4C();
    jolt.x = 0.0f;
    jolt.y = 0.0f;
    jolt.z = 0.0f;
    ia[0] = 0.0f;
    ia[1] = 0.0f;
    ib = 0.0f;
    body->src->v28(ia, &ib, (s32*)&ic);
}


void Recorder::vf4C(void) {
    ((VPx*)src)->v4C(); }

f32 Recorder::vf40(void) {
    return ((VPx*)src)->v40(); }

void Recorder::SetRumbleC(f32 a, f32 b) {
    ((VPx*)src)->v58(a, b); }

void Recorder::SetRumbleB(f32 strength, f32 turn, f32 coefficient) {
    ((VPx*)src)->SetRumbleB(strength, turn, coefficient);
}

void Recorder::SetRumbleA(f32 a, f32 b, f32 c) {
    ((VPx*)src)->v50(a, b, c); }

int Recorder::vf3C(void) {
    return PF(buf)->b2 != 0; }

int Recorder::Gear(void) {
    return PF(buf)->lvl - 1; }

f32 Recorder::ClutchEngagement(void) {
    u8 b = buf[6];
    return PadRange((u8)((b & 0xF0) | ((b >> 4) & 0xF)), 0.0f, 255.0f, 0.0f, 1.0f);
}

f32 Recorder::vf48(void) {
    return PadRange(buf[5], 0.0f, 255.0f, -1.0f, 1.0f);
}

f32 Recorder::vf44(void) {
    return PadRange(buf[4], 0.0f, 255.0f, -1.0f, 1.0f);
}

int Recorder::vf30(void) {
    return PF(buf)->b0 != 0; }

f32 Recorder::vf1C(void) {
    u8 b = buf[6];
    return PadRange((u8)(((b << 4) & 0xF0) | (b & 0xF)), 0.0f, 255.0f, 0.0f, 1.0f);
}

f32 Recorder::Steer(void) {
    return PadRange(*(u16*)buf, 0.0f, 65535.0f, -3.0f, 3.0f);
}

void Recorder::SetMaxGear(int gear) {
    ((VPx*)src)->v08(gear); }

u8 Recorder::vf64(void) {
    return cfg[1]; }

void PlayerDriver::vf38(const RVec3* dir, RVec3* b, int kind, u8* other) {
    f0C = gPhysicsFrame; }

void PlayerDriver::vf2C(void) {
    U32(GetPhysStats(), 0x0) = 0;
    s32 v = GetDeityCarLap(index);
    S32(GetPhysStats(), 0x4) = v;
    f32 a = body->f25CC;
    F32(GetPhysStats(), 0x8) = a;
    f32 b = fn_8018AE3C(body);
    F32(GetPhysStats(), 0xC) = b;
    f32 c = fn_8018AE4C(body);
    F32(GetPhysStats(), 0x10) = c;
}

u32 PlayerDriver::Flags(void) { return 0x20; }

void PlayerDriver::vf3C(const RVec3* v, RVec3* imp_, int a_, u8* other_) {
    jolt += *v;
}

void PlayerDriver::vf44(void) {
    f40 = 0.0f; }

void PlayerDriver::vf50(void) {}

u8 Recorder::vf5C(void) {
    return cfg[0]; }

u8 Recorder::vf60(void) {
    return cfg[2]; }



}  // extern "C"

