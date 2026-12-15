// Player car driver (0x8018FB18-0x8019309C): the PlayerDriver/LocalCar side of the car code - input
// to throttle/steer/brake, replay packet recording ("replaypkt"), force-feedback jolts ("ff_jolt"),
// the hybrid control mode, and the per-car wrapper objects that forward to the physics car. Names
// are guesses apart from the strings.
// BuildLocalPlayerCar makes the player's SpringCar ("LocalCar (player)") with a HybridDriver wrapping a
// PlayerDriver and an AI or park driver. PlayerDriver adds arcade assists and negates steering and roll in
// mirror mode; its input always goes through a Recorder that stores each tick's input for replays.
// Talks to: carbody, physdriver, aidriver, physics, amaster, options.
#include "game/common.h"
#include "game/csreplay.h"
#include "game/league.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/options.h"
#include "game/cmdline.h"
#include "game/log.h"
#include "game/dbgflag.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/red2.h"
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
#include "game/vecmul.h"
#include <math.h>



#define F32(p, o) (*(f32*)((u8*)(p) + (o)))
#define S32(p, o) (*(s32*)((u8*)(p) + (o)))
#define U32(p, o) (*(u32*)((u8*)(p) + (o)))

struct PFlags {
    u8 lvl : 3;
    u8 reverse : 1;
    u8 help : 1;
    u8 airlift : 1;
    u8 horn : 1;
    u8 throttle_pressed : 1;
};

#define PF(p) ((PFlags*)((u8*)(p) + 7))

f32 lbl_8055A468 = 7.5f;
f32 lbl_8055A46C = 12.5f;

#define kNegOne -1.0f
#define k255 255.0f
#define kTwo 2.0f
#define kNegThree -3.0f
#define kSix 6.0f
#define k65535 65535.0f


// A raw pad value mapped from [inLo, inHi] onto [outLo, outHi], clamped (helper name unproven).
static inline f32 PadRange(u32 v, f32 inLo, f32 inHi, f32 outLo, f32 outHi) {
    return LerpRange(inLo, inHi, outLo, outHi, (f32)v);
}
template <class O> static inline void PcAddScaled(O* o, const f32* a, const f32* d, f32 k) { o->x = a[0] + d[0] * k; o->y = a[1] + d[1] * k; o->z = a[2] + d[2] * k; }
#include "game/clamp01.h"
#include "game/tscale.h"


class IDriver;
class HybridDriver;
class PlayerDriver;
class RecorderIface;
struct Recorder;

extern "C" {
int HasArenaFinishDelayElapsed(void);
void SpotterUpdate(void);
void fn_801B6664(HybridDriver* p);
void SetCarBoostHeld(CarBody* car, int v);
void SwitchActiveDriver(HybridDriver* driver, IDriver* next);
void InitPlayerTires(HybridDriver* driver);
int IsPhysicsPacketPlayback(HybridDriver* p);
void SpotterSetCar(CarBody* car);
void ResetPlayerTires(s32 pad);
IDriver* GetHybridPlayerDriver(HybridDriver* driver);
void fn_801B6660(void);
void SpotterReset(void);
int IsSpotterStarted(void);
void SpotterEnd(void);
void SpotterBegin(void);
s32 fn_801293A4(void);
u8* GetPhysStats(void);
s32 GetDeityCarLap(s32 car);
f32 GetCarBounceX(CarBody* car);
f32 GetCarBounceZ(CarBody* car);
}

void operator delete(void* p);
void operator delete[](void* p);
void* operator new[](unsigned long n, const char* tag);

extern s32 gPhysicsFrame;

HybridDriver* gHybridDrivers[4];
u8* gReplayPacketBuffers[4];

s32 gHybridDriverCount;
f32 lbl_8055E51C;
u8 gDriverWarningShown;
u8 lbl_8055E521;
u8 lbl_8055E522;
u8 gShowDriverWarnings;
s32 gRecordedFrameCount;
u8 gForceAiDriver;
u8 lbl_8055E529;
u8 gDisableLowSpeedSteeringAssist;
u8 gAirliftEnabled;
u8 gAirliftHeld;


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
#include "game/eventtype.h"

void* operator new(unsigned long n, const char* tag);

/* Class name unproven */
// The car's input (physdriver.cpp's PhysDriver) and the replay Recorder that stands in for it, seen through one
// interface: every slot pure, destructor last (0x80). Only playcar builds a Recorder, so the
// table exists only as this unit's dead weak copy (retail's 0x84 zero block after the IDriver copy).
class RecorderIface {
public:
    virtual void SetMaxGear(int gear) = 0;
    virtual f32 Steer(f32 speed) = 0;
    virtual f32 Throttle(void) = 0;
    virtual f32 Brake(void) = 0;
    virtual f32 ClutchEngagement(void) = 0;
    virtual f32 EBrake(void) = 0;
    virtual int Gear(void) = 0;
    virtual void SetGear(int v) = 0;
    virtual void SetThrottle(f32 t) = 0;
    virtual int Horn(void) = 0;
    virtual int ThrottlePressed(void) = 0;
    virtual int Reverse(void) = 0;
    virtual int Help(void) = 0;
    virtual int Airlift(void) = 0;
    virtual f32 Look(void) = 0;
    virtual f32 Pitch(void) = 0;
    virtual f32 Roll(void) = 0;
    virtual int LookBack(void) = 0;
    virtual void SetRumbleA(f32 a, f32 b, f32 c) = 0;
    virtual void SetRumbleB(f32 strength, f32 turn, f32 coefficient) = 0;
    virtual void SetRumbleC(f32 a, f32 b) = 0;
    virtual u8 vf5C(void) = 0;
    virtual u8 vf60(void) = 0;
    virtual int vf64(void) = 0;
    virtual u8 vf68(void) = 0;
    virtual int vf6C(void) = 0;
    virtual int vf70(void) = 0;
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
    virtual int GetPacketSize(int x);
    virtual void ApplyPackets(int x, int y, int* outx, int* outy, f32 t);
    virtual int FillPacket(int x);
    virtual void Connect(void);
    virtual void Stop(void);
    virtual void Update(void);
    virtual void Reset(void);
    virtual void PostRace(void);
    virtual void OnHit(const RVec3* dir, RVec3* b, int kind, u8* other);
    virtual void OnImpulse(const RVec3* a_, RVec3* b_, int c, u8* d_);
    virtual void vf40(void);
    virtual void OnPlaced(void);
    virtual void v48(void);
    Recorder* rec;          // offset 0x4
    IDriver* ai;            // offset 0x8 (whoever drives when the player does not)
    PlayerDriver* player;   // offset 0xC
    IDriver* active;        // offset 0x10
    DeityBlob* deity;       // offset 0x14
    IdealFollower* ideal;   // offset 0x18
    s32 index;              // offset 0x1C
    CarBody* body;          // offset 0x20
    u8 help_held;                 // offset 0x24
    bool f25;               // offset 0x25
    bool f26;               // offset 0x26
    s32 pad;                // offset 0x28
    f32 progress_time;                // offset 0x2C
    f32 progress_distance;                // offset 0x30
    // Volatile (form provisional; user-approved 2026-11-17): retail keeps a store that MWCC's post-schedule peephole
    // deletes unless volatile.
    volatile bool can_progress;      // offset 0x34
    u8 pad35[3];
    u8 reset_tires_on_connect;                 // offset 0x38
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
    virtual void Update(void);
    virtual void Reset(void);
    virtual void OnHit(const RVec3* dir, RVec3* b, int kind, u8* other);
    virtual void OnImpulse(const RVec3* impulse, RVec3* imp_, int a_, u8* other_);
    virtual void OnPlaced(void);
    virtual void vf48(void);
    virtual void vf4C(FieldSaver* saver);
    virtual void vf50(void);
    bool autoShift;    // offset 0x4
    bool autoClutch;   // offset 0x5
    s32 padIndex;      // offset 0x8
    s32 last_hit_frame;           // offset 0xC: the frame of the last OnHit
    RVec3 jolt;        // offset 0x10
    f32 joltScale;     // offset 0x1C ("ff_jolt")
    f32 joltHist[4];   // offset 0x20
    s32 auto_reverse_state;           // offset 0x30: 0 without automatic shifting, 3 reversing, 4 driving, 5 and up about to reverse
    CarBody* body;     // offset 0x34
    RecorderIface* input;    // offset 0x38
    s32 index;         // offset 0x3C
    f32 roughness_rumble;           // offset 0x40
};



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
    if (prof->type == kEventCrush) {
        lbl_8055E522 = 0;
    }
    if (!ctl) {
        if (prof->type & kEventRaceFlag) {
            ctl = CreateAIDriver();
        } else if (prof->type == kEventZone) {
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
    s32 n = LeagueGetPlayerCount();
    for (int i = 0; i < n; i++) {
        gReplayPacketBuffers[i] = (u8*)operator new[](0x46500, "replaypkt");
    }
    DebugPrint("playcar: allocating %dK for replay", (u32)(n * 0x8CA0) * 8 / 1024);
}

void FreeReplayPktBuffers(void) {
    s32 n = LeagueGetPlayerCount();
    u8** a = gReplayPacketBuffers;
    for (int i = 0; i < n; i++) {
        delete[] * a;
        *a = 0;
        a++;
    }
}

int IsPlaybackFinished(void) {
    int r = 0;
    if (gPhysicsFrame + 1 >= gRecordedFrameCount || HasArenaFinishDelayElapsed()) {
        r = 1;
    }
    return r;
}

// Nothing calls this: it only keeps the int-to-float constant in its place in the data. Name unproven.
static f32 TickCountAsFloat(s32 ticks) { return (f32)ticks; }

}  // extern "C"

HybridDriver::HybridDriver(u32 ai_driver, u32 player_driver) {
    if (gHybridDriverCount == 0) {
        AllocateReplayBuffers();
    }
    gHybridDrivers[gHybridDriverCount++] = this;
    reset_tires_on_connect = 1;
    gDriverWarningShown = 0;
    gShowDriverWarnings = 0;
    ai = (IDriver*)ai_driver;
    player = (PlayerDriver*)player_driver;
    active = 0;
    rec = 0;
    pad = 0x10000;
    if (!IsSpotterStarted()) {
        SpotterBegin();
    }
    f32 t = 0.001f * (f32)fn_801293A4();
    f32 v = t - 5.0f;
    lbl_8055A46C = t;
    lbl_8055A468 = 0.5f > v ? 0.5f : v;
}


extern u8 gForceAiDriver;

extern "C" {
RecorderIface* GetOrCreatePhysDriver(s32 id);
DeityBlob* GetDeityCarByIndex(s32 id);
}

// The car's replay recorder (0x24): writes packets into the car's replay buffer.
struct Recorder : public RecorderIface {
    RecorderIface* src;
    u8* buf;
    s32 pos;
    u8 pad10;
    u8 cfg[4];
    u8 pad15[3];
    u8* start;
    s32 cap;
    s32 id;

    virtual void SetMaxGear(int gear);
    virtual f32 Steer(f32 speed);
    virtual f32 Throttle(void);
    virtual f32 Brake(void);
    virtual f32 ClutchEngagement(void);
    virtual f32 EBrake(void);
    virtual int Gear(void);
    virtual void SetGear(int gear);
    virtual void SetThrottle(f32 throttle);
    virtual int Horn(void);
    virtual int ThrottlePressed(void);
    virtual int Reverse(void);
    virtual int Help(void);
    virtual int Airlift(void);
    virtual f32 Look(void);
    virtual f32 Pitch(void);
    virtual f32 Roll(void);
    virtual int LookBack(void);
    virtual void SetRumbleA(f32 a, f32 b, f32 c);
    virtual void SetRumbleB(f32 strength, f32 turn, f32 coefficient);
    virtual void SetRumbleC(f32 a, f32 b);
    virtual u8 vf5C(void);
    virtual u8 vf60(void);
    virtual int vf64(void);
    virtual u8 vf68(void);
    virtual int vf6C(void);
    virtual int vf70(void);
    virtual void Buttons(void);
    virtual void SetRumble(int a);
    virtual void PushTiltHistory(void);
    virtual ~Recorder(void);

    Recorder(s32 n) {
        id = n;
        LeagueGetPlayerCount();
        cap = 36000;
        buf = start = gReplayPacketBuffers[n];
        src = GetOrCreatePhysDriver(n);
        pos = 0;
        gRecordedFrameCount = 0;
        if (IsReplayRecording()) {
            cfg[0] = src->vf5C();
            cfg[1] = src->vf64();
            cfg[2] = src->vf60();
            cfg[3] = src->vf68();
        }
    }
};


HybridDriver::~HybridDriver(void) {
    if (IsSpotterStarted()) {
        SpotterEnd();
    }
    delete rec;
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
    pad = ((CarBody*)car_)->ident.player_slot_flags & 3;
    Recorder* recorder = new ("repl_di") Recorder(pad);
    rec = recorder;
    player->input = recorder;
    f25 = S32(q_, 0x5C) == 0;
    f26 = S32(q_, 0x5C) != 0;
    body = (CarBody*)car_;
    index = ((CarBody*)car_)->index;
    deity = GetDeityCarByIndex(index);
    ideal = deity->Ideal();
    ai->Init(car_, q_);
    player->Init(car_, q_);
    if (OptProfile()) {
        gForceAiDriver = 1;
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
    if (!IsPhysicsPacketPlayback(this)) {
        if (rec && IsPhysicsPaused()) {
            rec->SetRumble(0);
        }
        if (active) {
            u32 f = active->Flags();
            if (!can_progress) {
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
    src->SetRumble(a); }

void HybridDriver::Connect(void) {
    SwitchActiveDriver(this, 0);
    SpotterSetCar(body);
    IDriver* cur = GetHybridPlayerDriver(this);
    if (cur != ai) {
        SwitchActiveDriver(this, ai);
    } else {
        SwitchActiveDriver(this, player);
    }
    SwitchActiveDriver(this, cur);
    if (reset_tires_on_connect) {
        reset_tires_on_connect = 0;
        ResetPlayerTires(pad);
    }
    Reset();
}

void HybridDriver::Stop(void) {
    SwitchActiveDriver(this, 0); }

// Surface types 0 and 1 suppress the off-road driver warning.
enum PlayMode { PLAY_MODE_0, PLAY_MODE_1 };

int is_road_surface(int surface) {
    int r = 0;
    if ((PlayMode)surface == PLAY_MODE_1 || (PlayMode)surface == PLAY_MODE_0) {
        r = 1;
    }
    return r;
}

}  // extern "C"

// One recorded replay frame (8 bytes).
struct ReplayPkt {
    u16 throttle;
    u8 throttle_input;
    u8 brake;
    u8 pitch;
    u8 roll;
    u8 clutch : 4;
    u8 ebrake : 4;
    u8 gear : 3;
    u8 reverse : 1;
    u8 help : 1;
    u8 airlift : 1;
    u8 horn : 1;
    u8 throttle_pressed : 1;
};

extern "C" u32 GetRecorderPacket(u8* p);

static inline ReplayPkt* CurPkt(Recorder* recorder) { return (ReplayPkt*)GetRecorderPacket((u8*)recorder); }
static inline void SetThrottle(Recorder* recorder, int throttle) { CurPkt(recorder)->throttle = throttle; }
static inline void SetV10(Recorder* recorder, int throttle_input) { CurPkt(recorder)->throttle_input = throttle_input; }
static inline void SetV14(Recorder* recorder, int brake) { CurPkt(recorder)->brake = brake; }
static inline void SetV18(Recorder* recorder, int clutch) { CurPkt(recorder)->clutch = clutch; }
static inline void SetV1C(Recorder* recorder, int ebrake) { CurPkt(recorder)->ebrake = ebrake; }
static inline void SetGear(Recorder* recorder, u8 gear) { CurPkt(recorder)->gear = gear; }
static inline void SetV34(Recorder* recorder, u8 reverse) { CurPkt(recorder)->reverse = reverse; }
static inline void SetV38(Recorder* recorder, u8 help) { CurPkt(recorder)->help = help; }
static inline void SetV3C(Recorder* recorder, u8 airlift) { CurPkt(recorder)->airlift = airlift; }
static inline void SetV2C(Recorder* recorder, u8 horn) { CurPkt(recorder)->horn = horn; }
static inline void SetV30(Recorder* recorder, u8 throttle_pressed) { CurPkt(recorder)->throttle_pressed = throttle_pressed; }
static inline void SetV44(Recorder* recorder, int pitch) { CurPkt(recorder)->pitch = pitch; }
static inline void SetV48(Recorder* recorder, int roll) { CurPkt(recorder)->roll = roll; }

extern f32 gPhysicsTime;  // race time
extern u8 lbl_8055E529;
extern f32 __float_epsilon[];  // FLT_EPSILON

extern "C" {
u32 GetRecorderPacket(u8* p);
int QuantizeTo16Bits(f32 x, f32 lo, f32 hi);
int ConvertRangeToByte(f32 x, f32 lo, f32 hi);
int QuantizeTo4Bits(f32 x, f32 lo, f32 hi);
void SetPhysicsFrame(s32 frame);
int IsPlayerDrivingCar(s32 car);
int IsPlayerActive(s32 car);
int IsPositionOffRoad(RVec3* p);
int IsChalListOpen(void);
void RespawnArenaCar(s32 car);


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
            gRecordedFrameCount = rec->pos = frame + 1;
        }
        SetThrottle(rec, QuantizeTo16Bits(rec->src->Steer(speed), kNegThree, 3.0f));
        SetV14(rec, ConvertRangeToByte(rec->src->Brake(), 0.0f, 1.0f));
        SetV10(rec, ConvertRangeToByte(rec->src->Throttle(), 0.0f, 1.0f));
        SetV18(rec, QuantizeTo4Bits(rec->src->ClutchEngagement(), 0.0f, 1.0f));
        SetV1C(rec, QuantizeTo4Bits(rec->src->EBrake(), 0.0f, 1.0f));
        SetGear(rec, rec->src->Gear() + 1);
        SetV34(rec, rec->src->Reverse());
        SetV38(rec, rec->src->Help());
        SetV3C(rec, rec->src->Airlift());
        SetV2C(rec, rec->src->Horn());
        SetV30(rec, rec->src->ThrottlePressed());
        SetV44(rec, ConvertRangeToByte(rec->src->Pitch(), kNegOne, 1.0f));
        SetV48(rec, ConvertRangeToByte(rec->src->Roll(), kNegOne, 1.0f));
    }
    if (IsReplayPlaying() && frame >= rec->pos - 1) {
        PausePhysics();
        SetPhysicsFrame(gPhysicsFrame);
    }
    this->rec->Buttons();
    if (body->airborne) {
        this->rec->PushTiltHistory();
    }
    if (!lbl_8055E529) {
        bool late = gPhysicsTime - body->placement_time < 0.4f;
        if (info->mode == 3 || gForceAiDriver || OptPaTest() || late) {
            SwitchActiveDriver(this, ai);
        } else if (f25) {
            if (!f26) {
                SwitchActiveDriver(this, player);
            } else {
                SwitchActiveDriver(this, ai);
            }
        } else if (info->mode == 1) {
            SwitchActiveDriver(this, ai);
        } else if (!IsPlayerDrivingCar(index) || IsPlayerActive(index)) {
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
        this->rec->SetRumble(0);
    }
    int landed = 0;
    if (this->rec->Help()) {
        if (!help_held) {
            landed = 1;
        }
        help_held = 1;
    } else {
        help_held = 0;
    }
    bool off = false;
    if (GetGameMode()->vE0(index, &off)) {
        if ((can_progress = !off)) {
            progress_time = MaxF(progress_time, now);
        }
    } else {
        CarBody* car = body;
        f32 dist = car->src->Ideal()->travel;
        f32 moved = dist - progress_distance;
        int stopped;
        int lap = (body->src->State()->flags >> 2) & 1;
        car = body;
        stopped = NearZero(car->damage);
        if (stopped) {
            stopped = now - car->placement_time >= 5.0f;
        }
        if (lap && stopped) {
            can_progress = 0;
        } else if (moved > kSix * Mph(40.0f) || moved < -500.0f || !stopped || !IsPositionOffRoad(&car->mtx.pos)) {
            progress_distance = dist;
            progress_time = MaxF(progress_time, now);
            can_progress = 1;
        } else if (now - progress_time > kSix) {
            can_progress = 0;
            progress_time = 1.0f + (now - kSix);
            progress_distance = Mph(40.0f) + (dist - kSix * Mph(40.0f));
        }
    }
    if (IsChalListOpen() || !lbl_8055E522) {
        progress_time = now;
        can_progress = 1;
    }
    if (!can_progress && landed) {
        can_progress = 1;
        progress_time = MaxF(progress_time, now);
        RespawnArenaCar(index);
    }
    if (!f26) {
        IdealPoint* seg = ideal->il.seg;
        if ((seg ? seg->type : 3) == 0) {
            f26 = 1;
            ideal->il.mode = 0;
        }
    }
    if (active == player && gShowDriverWarnings && !gDriverWarningShown) {
        int off = 0;
        for (int i = 0; i < 4; i++) {
            if (!is_road_surface(body->wheels[i].groundH)) {
                off = 1;
            }
        }
        if (off) {
            gDriverWarningShown = 1;
            PhobPrintPlayer(pad, "\x01" "Don't leave the road!");
        }
    }
}

int Recorder::Reverse(void) {
    return PF(buf)->reverse != 0; }

f32 Recorder::Throttle(void) {
    return PadRange(buf[2], 0.0f, 255.0f, 0.0f, 1.0f);
}

f32 Recorder::Brake(void) {
    return PadRange(buf[3], 0.0f, 255.0f, 0.0f, 1.0f);
}

int Recorder::Help(void) {
    return PF(buf)->help != 0; }

void Recorder::PushTiltHistory(void) {
    src->PushTiltHistory(); }

void Recorder::Buttons(void) {
    src->Buttons(); }

int QuantizeTo4Bits(f32 x, f32 lo, f32 hi) { return ((int)(0.5f + LerpRange(lo, hi, 0.0f, 255.0f, x)) >> 4) & 0xF; }

int ConvertRangeToByte(f32 x, f32 lo, f32 hi) { return (int)(0.5f + LerpRange(lo, hi, 0.0f, 255.0f, x)); }

int QuantizeTo16Bits(f32 x, f32 lo, f32 hi) { return (int)(0.5f + LerpRange(lo, hi, 0.0f, 65535.0f, x)); }

u32 GetRecorderPacket(u8* p) { return U32(p, 0x8); }

void UpdateHybridDriverControls(void) {
    HybridDriver** driver_slot = gHybridDrivers;
    for (int i = 0; i < gHybridDriverCount; i++) {
        (*driver_slot)->v48();
        driver_slot++;
    }
}

void UpdatePlayerCarControls(void) { UpdateHybridDriverControls(); }

void HybridDriver::Update(void) {
    IDriver* o = active;
    if (o) {
        o->Update();
    }
    SpotterUpdate();
}

void HybridDriver::Reset(void) {
    this->help_held = 1;
    this->f25 = 0;
    this->f26 = !this->f25;
    gDriverWarningShown = 0;
    Recorder* recorder = rec;
    if (IsReplayRecording()) {
        recorder->pos = 0;
        gRecordedFrameCount = 0;
    }
    recorder->buf = recorder->start;
    ai->Reset();
    player->Reset();
    SwitchActiveDriver(this, 0);
    SwitchActiveDriver(this, GetHybridPlayerDriver(this));
    SpotterReset();
    can_progress = 0;
    progress_distance = 0.0f;
    can_progress = 1;
    progress_time = 10.0f;
}

void HybridDriver::PostRace(void) {
    InitPlayerTires(this); }

void HybridDriver::OnHit(const RVec3* dir, RVec3* b, int kind, u8* other) {
    active->OnHit(dir, b, kind, other); }

void HybridDriver::OnImpulse(const RVec3* a_, RVec3* b_, int c, u8* d_) {
    if (!active) {
        return;
    }
    if (active == player && gShowDriverWarnings && !gDriverWarningShown && c != 1) {
        gDriverWarningShown = 1;
        PhobPrintPlayer(pad, "Hit object!");
    }
    active->OnImpulse(a_, b_, c, d_);
}

void HybridDriver::vf40(void) {
    fn_801B6664(this); }

void HybridDriver::OnPlaced(void) {
    IDriver* o = active;
    if (o) {
        o->OnPlaced();
    }
}

// Makes `next` the active driver (offset 0x10): the old one stops, the new one connects.
void SwitchActiveDriver(HybridDriver* driver, IDriver* next) {
    IDriver* cur = driver->active;
    if (next != cur) {
        if (cur) {
            cur->Stop();
        }
        driver->active = next;
        if (next) {
            next->Connect();
        }
    }
}

IDriver* GetHybridPlayerDriver(HybridDriver* driver) { return driver->player; }

int HybridDriver::GetPacketSize(int x) {
    int a = player->GetPacketSize(x);
    return a + ai->GetPacketSize(x + a);
}

void HybridDriver::ApplyPackets(int x, int y, int* outx, int* outy, f32 t) {
    int ax;
    int ay;
    int bx;
    int by;
    player->ApplyPackets(x, y, &ax, &ay, t);
    ai->ApplyPackets(x + ax, y + ay, &bx, &by, t);
    *outx = ax + bx;
    *outy = ay + by;
    fn_801B6660();
    body->look_back = 0;
}

int HybridDriver::FillPacket(int x) {
    int a = x + player->FillPacket(x);
    a = a + ai->FillPacket(a);
    return a - x;
}

PlayerDriver::PlayerDriver(void) {
    body = 0;
    input = 0;
    padIndex = -1;
}

int GetCarGear(CarBody* body);


void PlayerDriver::Connect(void) {
    RecorderIface* gb = input;
    body->f2680 = gb->vf68();
    body->steerYawDamping = 0;
    body->air_gravity_blend = 1.0f;
    bool shift = true;
    autoShift = shift;
    SyncOptionBool(input->vf6C(), "auto_shifting", &autoShift);
    autoClutch = true;
    SyncOptionBool(input->vf6C(), "auto_clutch", &autoClutch);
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
    auto_reverse_state = mode;
    bool stability = true;
    bool braking = true;
    bool hardcore = false;
    SyncOptionBool(input->vf6C(), "arc_stability_help", &stability);
    SyncOptionBool(input->vf6C(), "arcade_braking_help", &braking);
    SyncOptionBool(input->vf6C(), "hardcore_mode", &hardcore);
    if (DbgFlag(4)) {
        hardcore = true;
    }
    if (hardcore) {
        stability = false;
        braking = false;
    }
    input->SetGear(GetCarGear(body));
    input->SetThrottle(body->drive_throttle);
    padIndex = ((Recorder*)input)->id;
    jolt.x = 0.0f;
    jolt.y = 0.0f;
    jolt.z = 0.0f;
    memset(joltHist, 0, 0x10);
}

void Recorder::SetThrottle(f32 throttle) {
    src->SetThrottle(throttle); }

void Recorder::SetGear(int gear) {
    src->SetGear(gear);
    PF(buf)->lvl = gear + 1;
}

int Recorder::vf6C(void) {
    return src->vf6C(); }

u8 Recorder::vf68(void) {
    return cfg[3]; }

void PlayerDriver::Stop(void) {
    body->f2680 = 0;
    SetCarBoostHeld(body, 0);
    body->throttle_pressed = 0;
    input->SetRumble(0);
    body->look_back = 0;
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
    GetOrSetOptionFloat(input->vf70(), "ff_jolt", &joltScale);
}

int Recorder::vf70(void) {
    return src->vf70(); }

void PlayerDriver::SetCar(void* car_) {
    CarBody* car = (CarBody*)car_;
    body = car;
    index = car->index;
}

PlayerDriver::~PlayerDriver(void) {
    input = 0;
}

void PlayerDriver::Reset(void) {
    input->SetGear(0);
    if (auto_reverse_state) {
        auto_reverse_state = 4;
    }
    last_hit_frame = -1;
    roughness_rumble = 0.0f;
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

static inline void ResetPart(PartXf* x) {
    x->pos[0] = x->pos[1] = x->pos[2] = 0.0f;
    x->scl[0] = x->scl[1] = x->scl[2] = 1.0f;
    x->a = 1.0f;
    x->b = 1.0f;
}

void InitPlayerTires(HybridDriver* driver) {
    strcpy(gPlayerTires[driver->pad].name, driver->body->ident.model);
    for (int i = 0; i < 4; i++) {
        ResetPart(&gPlayerTires[driver->pad].parts[i]);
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

void PlayerDriver::vf4C(FieldSaver* saver) {
    SaveField fields[3] = {
        {&autoShift, 1, "auto_shifting"},
        {&autoClutch, 1, "auto_clutch"},
        {0, 0, 0},
    };
    input->SetGear(GetCarGear(body));
    saver->Save(fields);
}

void UpdatePlayerAutoReverse(PlayerDriver* driver) {
    if (driver->auto_reverse_state == 0) {
        return;
    }
    CarBody* body = driver->body;
    if (body->airTime > 1.0f) {
        driver->auto_reverse_state = 4;
        return;
    }
    f32 speed = driver->input->Brake();
    int busy = driver->input->Horn();
    bool moving = speed > 0.1f;
    body = driver->body;
    f32 d = PSVECDotProduct(&body->mtx.rot.z, &body->vel);
    int steady;
    if (driver->auto_reverse_state == 4) {
        steady = moving && d < Mph(2.0f);
    } else {
        steady = moving && d < Mph(6.0f);
    }
    if (!steady || busy) {
        driver->auto_reverse_state = 4;
    } else if (driver->auto_reverse_state == 4) {
        driver->auto_reverse_state = 5;
    } else if (driver->auto_reverse_state >= 5) {
        if (++driver->auto_reverse_state - 5 == 29) {
            driver->auto_reverse_state = 3;
        }
        if (d < -Mph(3.0f)) {
            driver->auto_reverse_state = 3;
        }
    }
}

int Recorder::Horn(void) {
    return PF(buf)->horn != 0; }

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
extern u8 gDisableLowSpeedSteeringAssist;
extern u8 gAirliftEnabled;
extern u8 gAirliftHeld;
extern f32 gPhysicsTime;  // race time
extern f32 __float_epsilon[];  // FLT_EPSILON

extern "C" {
f32* fn_8018AE5C(CarBody* car);
int GetCarGearCount(CarBody* car);
void SetCarSteering(CarBody* car, f32 steer);
void SetCarThrottle(CarBody* car, f32 throttle);
void SetCarBrake(CarBody* car, f32 brake);
void SetCarClutchEngagement(CarBody* car, f32 engagement);
void SetCarHandbrake(CarBody* car, f32 handbrake);
void RequestCarGear(CarBody* car, int gear);
void RequestCarAutoShift(CarBody* car);
void SetCarPitchInput(CarBody* car, f32 pitch);
void SetCarRollInput(CarBody* car, f32 roll);
f32 fn_8018AE54(CarBody* car);
Rumble* FindAssocEntry(s32 car, int a);


// The player driver's frame: reads the controller into steering, throttle, brake and clutch, applies the
// arcade assists (in-air pitch and roll control, a nose-down push while boosting) and the replay/rumble hooks,
// then works out the force-feedback wobble from the wheels and the car's spin.

/* PROVISIONAL (game/buildquery.h, FACTS 2026-11-17 02:20 and 13:40). Between the lean read and the first vector
   statement of the nose-down push retail had a test that only the back end folds, after its first scheduling pass:
   the lean read is scheduled in a block of its own, air is still live there, and air takes f28 instead of sharing
   lean's f30 (every saved FPR after it follows). 1100/1100, same opcodes as retail. What the original tested is
   unknown (checked with a native compiler replay). */
/* Helper name unproven: the nose-down push while boosting, as its own inline. Retail colours `lean` second of all
   saved FPRs (f30, before dir): an inline's objects number above the caller's locals, and lean is the first one
   declared here. The -3000 * air factor is written in each product: retail's factor is a code-generation temporary
   (f2), not a named value. Open: retail also keeps `air` alive up to the lean load (native
   compiler replay). */
static inline void NoseDown(PlayerDriver* driver, f32 air, f32 fwd, RVec3& f, RVec3& at2) {
    // Coefficient name unproven: this named scale preserves retail's first-pass load order.
    f32 forceScale = -3000.0f;
    f32 lean;
    f32 q;
    CarBody* car;
    car = driver->body;
    lean = car->steerAmount;
    BuildKind build = BuildMode();
    if (build == kBuildRetail) {
        PcAddScaled(&f, &car->mtx.rot.z.x, &car->mtx.rot.y.x, 0.0f);
        f32 b;
        f.x *= forceScale * air;
        f.y *= forceScale * air;
        f.z *= forceScale * air;
        b = driver->input->Brake();
        q = lean * lean;
        f.x *= b;
        f.y *= b;
        f.z *= b;
        q = 1.0f - q;
        f.x *= q;
        f.y *= q;
        f.z *= q;
        PcAddScaled(&at2, &car->mtx.pos.x, &car->mtx.rot.z.x, -2.0f);
        if (fwd > -Mph(8.0f)) {
            driver->body->AddForceAt(f, at2);
        }
    }
}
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
    MatRows spin;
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
    UpdatePlayerAutoReverse(this);
    f32 fwd;
    f32 ia[2];
    lbl_8055E51C = PSVECMag((const Vec*)fn_8018AE5C(body));
    f32 ic;
    car = body;
    f32 rough;
    fwd = PSVECDotProduct(&car->vel, &car->mtx.rot.z);
    f32 sp;
    f32 ga;
    f32 engaged = input->vf64() ? 1.0f : 0.0f;
    f32 sum;
    if (!((GetPhysicsRaceOpts()->flags & 2))) {
        dir = 1.0f;
    } else {
        dir = kNegOne;
    }
    input->SetMaxGear(GetCarGearCount(body));
    gProxerPtr->SortCar(index);
    car = body;
    sp = AbsD(PSVECDotProduct(&car->vel, &car->mtx.rot.z));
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
    body->throttle_pressed = input->ThrottlePressed();
    if (GetPhysicsRaceOpts()->type & 0x20000) {
        air = 1.0f;
    } else {
        air = 0.5f;
    }
    if (gPhysicsFrame - last_hit_frame > 10 && (car = body)->drive_throttle > 0.9f && fwd < Mph(10.0f) &&
        car->airborne >= 3 && !gDisableLowSpeedSteeringAssist) {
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
        f32 tr = body->drive_brake;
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
    if (body->airborne >= 3 && input->Brake() > 0.1f) {
        NoseDown(this, air, fwd, f, at2);
    }
    if (auto_reverse_state != 3) {
        SetCarBrake(body, input->Brake());
    } else {
        SetCarBrake(body, 0.0f);
    }
    SetCarHandbrake(body, input->EBrake());
    SetCarPitchInput(body, input->Pitch());
    SetCarRollInput(body, dir * input->Roll());
    cl = input->ClutchEngagement();
    if (input->Reverse() || auto_reverse_state == 3) {
        RequestCarGear(body, -1);
        car = body;
        if (PSVECDotProduct(&car->vel, &car->mtx.rot.z) < Mph(15.0f) ||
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
        if (body->driven_wheel_speed > 0.0f || GetCarGear(body) > 0 ||
            input->Throttle() > 0.5f) {
            RequestCarAutoShift(body);
        }
    } else {
        RequestCarGear(body, input->Gear());
        input->SetGear(GetCarGear(body));
    }
    c = 1.0f - input->EBrake();
    SetCarClutchEngagement(body, MaxF(cl, c));
    if (gAirliftEnabled && input->Airlift()) {
        int calm;
        calm = (f32)__fabs(body->damage) <= __float_epsilon[0];
        if (!gAirliftHeld && (gAirliftEnabled || calm)) {
            RespawnArenaCar(index);
        }
        gAirliftHeld = 1;
    } else {
        gAirliftHeld = 0;
    }
    hold = input->Horn();
    if (IsPhysicsFrozen() || IsChalListOpen()) {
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
        if (DbgFlag(8)) {
            Rumble* r;
            r = FindAssocEntry(index, 0);
            if (r) {
                RumbleMsg msg = {0};
                msg.kind = input->Horn();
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
    yaw = -PSVECDotProduct(&jolt, &body->mtx.rot.x);
    side = (f32)__fabs(PSVECDotProduct(&jolt, &body->mtx.rot.z));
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
        mag += AbsFloat(h);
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
    rough = PSVECMag(&c4->push);
    lim = body->stallTime;
    lim = MinF(1.0f, 10.0f * lim);
    ga = 0.033000004f * rough + lim;
    roughness_rumble = 0.8f * roughness_rumble + 0.0039600004f * rough;
    gb = roughness_rumble + 0.2f * MaxF(MinF(1.0f, grip), 0.0f);
    fn_8018AE54(body);
    odd = (gPhysicsFrame >> 1) & 1;
    if (!IsPhysicsFrozen() && IsReplayRecording() && !IsChalListOpen() &&
        NearZero(body->damage)) {
        const Vec* v;
        f32 buzz;
        f32 str;
        f32 airt;
        c5 = body;
        fmod(gPhysicsTime, 1.0);
        buzz = (0.25f * ga + 0.25f * gb) * (odd ? kNegOne : 1.0f);
        input->SetRumbleA(0.0f, GetCarBounceZ(c5) * 0.25f, wob + buzz);
        f32 turn;
        c5 = body;
        str = 1.0f;
        str *= MaxF(MinF(1.0f, c5->speed / Mph(10.0f)), 0.0f);
        TScale(&w, &c5->avel, -0.05f);
        /* The spin vector's length reuses mag (the wobble sum above is finished): a second lifetime of a reused
           variable is numbered above every named local, which is where retail colours it (f24, obtained before
           cl / grip / yaw / initialSteer take it). */
        mag = PSVECMag(&w);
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
               entry, the y and z diagonals computed into named locals ahead of their rows. */
            xx = ax * ax;
            yy = ay * ay;
            zz = az * az;
            t = 1.0f - cs;
            spin.x.Set(cs + t * xx, ay * (t * ax) + sn * az, az * (t * ax) - sn * ay);
            yDiag = cs + t * yy;
            spin.y.Set(ay * (t * ax) - sn * az, yDiag, az * (t * ay) + sn * ax);
            zDiag = cs + t * zz;
            spin.z.Set(az * (t * ax) + sn * ay, az * (t * ay) - sn * ax, zDiag);
        } else {
            spin.Identity();
        }
        f32 sl;
        f32 ref;
        v = &body->mtx.rot.x;
        CarBody* c6;
        MulVec(&u, v, &spin.x);
        f32 sr2 = c5->wheels[1].comp;
        f32 sl2 = c5->wheels[0].comp;
        slip = MaxF(0.0f, 1.0f - 0.5f * (sl2 + sr2));
        str *= slip;
        ref = 0.1f;
        ref = MaxF(ref, body->speed);
        turn = PSVECDotProduct(&body->vel, &u) / ref;
        turn = MaxF(MinF(0.9f, 10.0f * turn), -0.9f);
        c6 = body;
        sl = MaxF(MinF(1.0f, (f32)__fabs(c6->steerAmount) / 0.25f), 0.0f);
        turn *= sl;
        f32 coefficient = 0.9f;
        airt = MaxF(c6->wheels[0].slip, 0.0f) + MaxF(c6->wheels[1].slip, 0.0f);
        str *= MinF(1.0f / In(2.0f) * airt, 1.0f);
        input->SetRumbleB(str, turn, coefficient);
        input->SetRumbleC(ga, gb);
        input->SetRumble(1);
    } else {
        input->SetRumble(0);
    }
    input->Look();
    body->look_back = input->LookBack();
    jolt.x = 0.0f;
    jolt.y = 0.0f;
    jolt.z = 0.0f;
    ia[0] = 0.0f;
    ia[1] = 0.0f;
    ib = 0.0f;
    body->src->v28(ia, &ib, (s32*)&ic);
}


int Recorder::LookBack(void) {
    return src->LookBack(); }

f32 Recorder::Look(void) {
    return src->Look(); }

void Recorder::SetRumbleC(f32 a, f32 b) {
    src->SetRumbleC(a, b); }

void Recorder::SetRumbleB(f32 strength, f32 turn, f32 coefficient) {
    src->SetRumbleB(strength, turn, coefficient);
}

void Recorder::SetRumbleA(f32 a, f32 b, f32 c) {
    src->SetRumbleA(a, b, c); }

int Recorder::Airlift(void) {
    return PF(buf)->airlift != 0; }

int Recorder::Gear(void) {
    return PF(buf)->lvl - 1; }

f32 Recorder::ClutchEngagement(void) {
    u8 b = buf[6];
    return PadRange((u8)((b & 0xF0) | ((b >> 4) & 0xF)), 0.0f, 255.0f, 0.0f, 1.0f);
}

f32 Recorder::Roll(void) {
    return PadRange(buf[5], 0.0f, 255.0f, -1.0f, 1.0f);
}

f32 Recorder::Pitch(void) {
    return PadRange(buf[4], 0.0f, 255.0f, -1.0f, 1.0f);
}

int Recorder::ThrottlePressed(void) {
    return PF(buf)->throttle_pressed != 0; }

f32 Recorder::EBrake(void) {
    u8 b = buf[6];
    return PadRange((u8)(((b << 4) & 0xF0) | (b & 0xF)), 0.0f, 255.0f, 0.0f, 1.0f);
}

f32 Recorder::Steer(f32 speed) {
    return PadRange(*(u16*)buf, 0.0f, 65535.0f, -3.0f, 3.0f);
}

void Recorder::SetMaxGear(int gear) {
    src->SetMaxGear(gear); }

int Recorder::vf64(void) {
    return cfg[1]; }

void PlayerDriver::OnHit(const RVec3* dir, RVec3* b, int kind, u8* other) {
    last_hit_frame = gPhysicsFrame; }

void PlayerDriver::Update(void) {
    U32(GetPhysStats(), 0x0) = 0;
    s32 v = GetDeityCarLap(index);
    S32(GetPhysStats(), 0x4) = v;
    f32 a = body->driven_wheel_speed;
    F32(GetPhysStats(), 0x8) = a;
    f32 b = GetCarBounceX(body);
    F32(GetPhysStats(), 0xC) = b;
    f32 c = GetCarBounceZ(body);
    F32(GetPhysStats(), 0x10) = c;
}

u32 PlayerDriver::Flags(void) { return 0x20; }

void PlayerDriver::OnImpulse(const RVec3* impulse, RVec3* imp_, int a_, u8* other_) {
    jolt += *impulse;
}

void PlayerDriver::OnPlaced(void) {
    roughness_rumble = 0.0f; }

void PlayerDriver::vf50(void) {}

u8 Recorder::vf5C(void) {
    return cfg[0]; }

u8 Recorder::vf60(void) {
    return cfg[2]; }



}  // extern "C"

