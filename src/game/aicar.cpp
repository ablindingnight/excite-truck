// Drives computer trucks and takes over for players on the grid, at the finish, just after respawn or on event orders.
// Outside pauses and interludes six passes on odd physics frames get speed/time, spot stuck trucks, scan traffic,
// pick a point and speed for passing, clearance and obstacles, set controls and clear follower counts. Sleeping drivers
// refresh and brake. Every 128 active updates drivers check lost time and impairment. Stuck trucks keep their target
// and try reverse only with both rear wheels down. Heat can block boost until a computer driver's heat timer expires.
// Outside Crush, Orbit adjusts AI speeds. It can turn off when time runs short. While player 1 races, each AI racer
// takes a free target gap relative to player 1. Gaps drift within limits of 360 m behind to 270 m ahead, then freeze
// at actual gaps in the last 640 m. From 30 m behind its target to 90 m ahead, a truck's base speed factor falls from
// the table high (0.85-1.14) to its low (0.42-1.00). Near player 1 (30 m behind to 240 or 360 m ahead), most tables
// limit that factor more tightly. Difficulty can trim it. A truck near the top factor, over 50-400 m behind player 1,
// gains up to 0.6, most on straights. Until 2400 m ahead of target, the truck skips the 1.7 air gravity multiplier and
// clears heat if boost is allowed. Over 210-330 m behind target it drops collision shapes. Over 150 or 600 m ahead of
// target and above 10 mph it aims for obstacles. Over 200-400 m behind player 1, above 100 mph, below target speed and
// steering nearly straight, it gets a push. Unused: freezing physics would brake trucks. No pit stops, following,
// Orbit parking or debug rival chase occur. The 5-13 s pass delay needs a nonfinite timer, but it only takes 0 or -1.
// No one reads the AI commands or fills the extra driver list. See orbit.cpp, orbit.val, aiexc.h and aiflags.h.
#include "game/orbit.h"
#include "game/vec3_inl.h"
#include "game/v2ops.h"
#include "game/aiskill.h"

struct ILPos;
#include "game/amaster.h"
#include "game/ground.h"
#include <revolution/MTX/vec.h>
#include "game/buildquery.h"
#include "game/lerpv2.h"
#include "game/common.h"
#include "game/idealres.h"
#include "game/ease.h"
#include "game/gamemode.h"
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

struct NearCar;
struct DeityBlob;






// Inline container, not a four-float vector: data/capacity/count/state at 0/4/8/C, then 0x600 bytes.
// The header differs from SimpleArray and FixedSimpleArray. This version keeps the payload as raw bytes.
struct AIVecBase {
    // Clears the pointer to the global AI vector's own buffer during base destruction.
    ~AIVecBase(void) { data = 0; }
    // Set to AIVec's buf by its constructor and cleared by this destructor; nothing reads it.
    u8* data;  // offset 0x0
};

struct AIVec : AIVecBase {
    // Starts empty with capacity 0x80 and data pointing at the built-in buffer.
    AIVec(void) {
        cap = 0x80;
        data = buf;
        count = 0;
        unkC = 0;
    }
    // Only the unused static vector needs teardown. Its base clears the pointer to the embedded buffer.
    ~AIVec(void) {}
    // Capacity, set to 0x80 and never read; the only AIVec, lbl_80434A10, is never used.
    s32 cap;   // offset 0x4
    s32 count; // offset 0x8
    // Only zeroed by the constructor; never read.
    s32 unkC;  // offset 0xC
    // 0x600 bytes of storage that data points at; nothing reads them.
    u8 buf[0x600];
};

class AIDriver;
class ListedDriver;
AIDriver* gAiDrivers[kRaceCarSlots];  // AI drivers by car
struct DriverList {
    // Nothing adds to this list, so it stays empty and the v48 loop in UpdateAiDrivers never runs.
    ListedDriver* items[kRaceCarSlots];
    s32 count;
} gAiDriverList;

f32 gAiCarWidth = 100000.0f;
f32 gAiCarLength = -100000.0f;

s32 gAiDisabledMode; // what a disabled car does: 0 sleep (crush event), 1 pit. Its only write gives 0 or 1, so the switch's case 2 (restore damage) is unreachable here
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
s32 lbl_8055E578;  // written, never read
f32 gAiDistanceAccumulator;
u8 lbl_8055E580;  // written, never read
f32 gAiMinOverheatTime;
f32 gAiMaxOverheatTime;
AIVec lbl_80434A10;  // never used

// How far v is along the ramp that starts at lo and is range long (0 at lo, 1 at lo + range). Three users, all the
// 1.5 s line-switch blend: the speed, the position and the lateral offset.
static inline f32 AiRamp(f32 v, f32 lo, f32 range) { return (v - lo) / range; }

#include "game/idriver_inl.h"

// A driver for gAiDriverList; nothing adds to that list, and the out-of-line destructor only removes it. IDriver's
// Init, Connect and Stop stay pure, as does v48.
class ListedDriver : public IDriver {
public:
    virtual ~ListedDriver(void);
    virtual void v48(void) = 0;  // called on every listed driver (slot 0x48).
};


// The AI driver (aidriver.cpp's new AIDriver). fXX names are offsets.
#include "game/aicar.h"
#include "game/floatops.h"
#include "game/aiflags.h"

// Marks car's connected AI driver as asked by driver (its talk.car, read by ClearAiTalkCar) and keeps v in driver's
// talk.f1 (read by GetAIYieldState); returns 0, doing neither, when car has no connected AI driver.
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

// Reads talk.f1 from the connected driver indexed by car, or returns zero.
// The driver argument d is unused.
int GetAIYieldState(AIDriver* d, int car) {
    AIDriver* driver = gAiDrivers[car];
    if (driver && driver->connected) {
        return driver->talk.f1;
    }
    return 0;
}

// ApplyAiSideClearance gets one and clears talk.car to 0xFF on a byte match,
// or gets zero without a change.
int ClearAiTalkCar(AIDriver* driver, int car) {
    if (driver->talk.car == (u8)car) {
        driver->talk.car = 0xFF;
        return 1;
    }
    return 0;
}

// Sets the indexed AI driver's lift timer to 20 if that driver exists.
void SetAiLiftTimer(AIDriver* d, int car) {
    AIDriver* driver = gAiDrivers[car];
    if (driver) {
        driver->talk.liftTimer = 20;
    }
}

// Increments the indexed driver's follower count if present. The zero follow budget blocks this call.
void CountAIFollower(AIDriver* d, int car) {
    AIDriver* driver = gAiDrivers[car];
    if (driver) {
        driver->talk.follower_count++;
    }
}

// The disabled follow path checks the target driver's talk.f2 here. An empty slot gives zero.
int GetAiTalkFlag(AIDriver* d, int car) {
    AIDriver* driver = gAiDrivers[car];
    if (driver) {
        return driver->talk.f2;
    }
    return 0;
}

// Interpolates from a to b using 1 minus curvature divided by len, clamped to the range 0..1.
f32 CalculateAiLookaheadTime(f32 curvature, f32 a, f32 b, f32 len) {
    f32 k = Clamp(1.0f - curvature / len, 0.0f, 1.0f);
    return Lerp(a, b, k);
}

// Clamps 1 minus curvature divided by the line's peak curvature to the range from gAiMinTemperance to 1.
f32 GetAITemperance(f32 curvature, f32 len) {
    f32 x = 1.0f - curvature / len;
    f32 lo = gAiMinTemperance;
    return Clamp(x, lo, 1.0f);
}

// Normalize a 3D vector in place, never dividing by less than 0.01.
static inline void SafeNormalizeVector(RVec3* v) {
    f32 m = PSVECMag(v);
    m = MaxF(0.01f, m);
    f32 inv = 1.0f / m;
    ScaleVector(v, *v, inv);
}

// True for the two calm driving modes: 0 and finished.
static inline int IsCalm(AIDriver* driver) {
    return driver->mode == 0 || driver->mode == kAiModeFinished;
}

// Turns in (x across, y ahead along frame's z axis flattened to x-z) into a world x-z point about frame->pos.
void TransformPoint2DToWorld(V2* out, const V2* in, const ValMatrix* frame) {
    V2C org;
    V2 side;
    V2C dir;
    V2 r;
    dir.SetXZ(frame->rot.z);

    f32 len = (f32)sqrt(Len2(dir.x, dir.y));
    len = MaxF(0.01f, len);
    f32 inv = 1.0f / len;
    ScaleVector2f(&dir, &dir, inv);
    org.SetXZ(frame->pos);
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
    *out = r;
}

// Turns world x-z point in into frame's local x-z: x across and y ahead along its z axis flattened to x-z, from
// frame->pos (ToAiCarLocalXZ uses it on the car's world frame).
void TransformPointToLocalXZ(V2* out, const V2* in, const ValMatrix* frame) {
    V2C org;
    V2 side;
    V2C dir;
    V2 rel;
    dir.SetXZ(frame->rot.z);

    f32 len = (f32)sqrt(Len2(dir.x, dir.y));
    len = MaxF(0.01f, len);
    f32 inv = 1.0f / len;
    ScaleVector2f(&dir, &dir, inv);
    org.SetXZ(frame->pos);
    side.x = dir.y;
    side.y = -dir.x;
    rel.x = in->x - org.x;
    rel.y = in->y - org.y;
    f32 x = Dot2D(rel.x, rel.y, side.x, side.y);
    f32 y = Dot2D(rel.x, rel.y, dir.x, dir.y);
    out->x = x;
    out->y = y;
}

// Replaces the drive target's world XZ with sideways and forward offsets from the car.
void ToAiCarLocalXZ(AIDriver* driver, V2* v) { TransformPointToLocalXZ(v, v, &driver->body->world); }

// Notes times.bumped when a 'PCAR' body bumps the car. Under DbgFlag(0x20) a hard bump makes that car rival, and
// a second one from rival kicks it upward and clears rival.
void AIDriver::OnImpulse(const RVec3* impulse, const RVec3* at, int kind, u8* other) {
    int isCar = other && ((RigidBody*)other)->type == 'PCAR';
    if (isCar) {
        times.bumped = now.time;
        if (DbgFlag(0x20)) {
            f32 impulse_length_sq = PSVECDotProduct(impulse, impulse);
            if (impulse_length_sq > 562500.0f) {
                s32 id = ((CarBody*)other)->index;
                s32 cur = rival;
                if (cur == id) {
                    CarBody* car = GetRaceCarRec(cur);
                    f32 up_impulse = 2000.0f + impulse_length_sq / 5000.0f;
                    up_impulse = MaxF(up_impulse, 5000.0f);
                    car->AddImpulse(1.0f, RVec3(500.0f, up_impulse, 500.0f), *at);
                    rival = -1;
                } else {
                    rival = id;
                }
            }
        }
    }
}

// 1 when the headings cross (|dot of the mtx.rot.z axes| under 0.5) and b is further ahead along a's heading than a is
// along b's, else 0. AIDriver::OnHit adds 0.1 to hitBrake on 1.
int ShouldBrakeForCrossingCar(RigidBody* a, RigidBody* b) {
    int r = 0;
    if (FAbs(PSVECDotProduct(&a->mtx.rot.z, &b->mtx.rot.z)) < 0.5f) {
        RVec3 d;
        SubtractVec3(&d, b->mtx.pos, a->mtx.pos);
        f32 s = PSVECDotProduct(&d, &a->mtx.rot.z);
        r = s > -PSVECDotProduct(&d, &b->mtx.rot.z);
    }
    return r;
}

// Zeros both wander endpoints and starts the interpolation clock at the current physics time.
void AIDriver::OnPlaced(void) {
    wander.tgt = 0.0f;
    wander.start = 0.0f;
    wander.t0 = gPhysicsTime;
}

// On a hit: raises hitBrake for a 'PCAR' ahead moving askew over 10 mph or a crossing car, and stuck for kind 1002
// (0x3EA, the 'spring' surface) or a kind under 1000 pushing back under 50 mph (0x6D: under 5 mph, not mode 1); 0x6D
// also clears talk.f2.
void AIDriver::OnHit(const RVec3* force, const RVec3* at, int kind, u8* other) {
    if (other) {
        RigidBody* other_body = (RigidBody*)other;
        if (other_body->type == 'PCAR') {
            RVec3 rel;
            SubtractVec3(&rel, other_body->mtx.pos, body->mtx.pos);
            if (PSVECDotProduct(&rel, &body->mtx.rot.z) > 0.0f) {
                f32 forward_speed = PSVECDotProduct(&other_body->vel, &other_body->mtx.rot.z);
                if (forward_speed > Mph(10.0f)) {
                    if (FAbs(PSVECDotProduct(&other_body->vel, &other_body->mtx.rot.x) / forward_speed) >
                        0.176f) {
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
    if (kind < 1000 && PSVECDotProduct(force, &body->world.rot.z) < 0.0f) {
        RVec3 n = *force;
        SafeNormalizeVector(&n);
        if (FAbs(PSVECDotProduct(&n, &body->world.rot.z)) > 0.5f) {
            f32 v = now.speed;
            if (v < Mph(50.0f)) {
                if (kind != kSurfaceCar || v < Mph(5.0f)) {
                    if (mode != kAiModeGrid || kind != kSurfaceCar) {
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
    case kSurfaceCar:
        talk.f2 = 0;
        break;
    }
}

void WakeAiDriver(AIDriver* driver);
void TryPitAiCar(AIDriver* driver, const char* why);

// Unused command. Would reset the driver before letting it take full updates again.
void AIDriver::Wake(void) { WakeAiDriver(this); }

// Unused command. Would ask the car to pull over unless already pitting or still racing as a player.
inline void AIDriver::Pit(void) { TryPitAiCar(this, "console"); }

// AI debug console commands: name and handler.
struct AICommand {
    // Console command word of gAICommands; nothing reads that table, so no command runs from it.
    const char* name;
    void (AIDriver::*fn)(void);
};

AICommand gAICommands[4] = {
    {"wake", &AIDriver::Wake},
    {"sleep", &AIDriver::Sleep},
    {"pit", &AIDriver::Pit},
    {"wreck", &AIDriver::Wreck},
};

// The "wreck" entry of gAICommands: an impulse along world z, applied 10 along world x from the car, so it also turns.
void AIDriver::Wreck(void) {
    RVec3 impulse;
    RVec3 at;
    RVec3 offset;
    impulse.x = 0.0f;
    impulse.y = 0.0f;
    impulse.z = Lbf(3000.0f);
    CarBody* car = body;
    offset.x = 10.0f;
    offset.y = 0.0f;
    offset.z = 0.0f;
    AddVec3(&at, car->world.pos, offset);
    body->AddImpulse(1.0f, impulse, at);
}

// AIDriver::AIDriver (aidriver.cpp's new AIDriver calls it).
AIDriver::AIDriver(void) {
    Followers* m = &lines;
    m->switchTime = -999.0f;
    m->cur.SetLine(0);
    m->prev.SetLine(0);
    body = 0;
    index = -1000;
}

void SetAiSteerDamping(AIDriver* driver, int on);
void LogAiDriverEvent(AIDriver* d, const char* why);

// Connects the driver (IDriver::Connect; SpringCar Init/Reset/SetController and HybridDriver::SwitchActive call it):
// copies wheel_lock, turns steering damping on and resets. If already connected, only calls silent DebugPrint.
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

// Clears the driver's connected flag and sets the body's nAdded count to nSub.
void AIDriver::Stop(void) {
    connected = 0;
    body->nAdded = body->nSub;
}

// SpringCar and HybridDriver delete through IDriver. Index -1000 skips
// the slot clear. The live driver count always drops.
AIDriver::~AIDriver(void) {
    s32 id = index;
    if (id != -1000) {
        gAiDrivers[id] = 0;
    }
    gLiveAiDriverCount--;
}

// Binds the driver to car and its gAiDrivers slot; the first live driver also sets the shared AI values (car size
// from the league, gAiDisabledMode, the AI tunables). Then Reset.
void AIDriver::Init(CarBody* car, CarDesc* desc) {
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
        gAiLineLength = ideal->line->Length(0);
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

// Moves disabled Crush drivers and cars almost stopped in pit step two to idle updates on the next pass.
void AIDriver::Sleep(void) { asleep = 1; }

// Resets the driver, then clears asleep even if Reset set it. Only the unused wake command calls this.
void WakeAiDriver(AIDriver* driver) {
    driver->Reset();
    driver->asleep = 0;
}

// Reset stores the stream-3 draw directly. The overheat check after the four-second turbo wait adds it to now.
f32 PickAiOverheatTime(void) { return GetRandomFloatInRange(3, gAiMinOverheatTime, gAiMaxOverheatTime); }

void UpdateAiLinePosition(AIDriver* driver, f32 at_time);

// Clears both avoidance counts and valid flags without erasing hits.
// Sets left.best to -1000 and right.best to 1000.
static inline void ResetAvoidanceSides(AIDriver::Avoid& avoid) {
    avoid.left.count = 0;
    avoid.left.best = -1000.0f;
    avoid.right.count = 0;
    avoid.right.best = 1000.0f;
    avoid.right.valid = 0;
    avoid.left.valid = 0;
}

// Puts the driver back in its starting state (from Init, Connect, Wake and HybridDriver::Reset): clears its state
// blocks, sets its past times to -1000 (held to -1), picks an overheat time, marks a non-player car asleep under
// physics flag 0x800 (only during InitializeRacePhysics: physics.cpp GetPhysicsFlags), sets the skill
// to 1 while orbit is on (every mode but Crush), attaches player cars to the lines, and starts mode 6.
void AIDriver::Reset(void) {
    f32 reset_time = gPhysicsTime;
    gAiDistanceAccumulator = 0.0f;
    gAiPackOffTrackMode = GetPhysicsMode() == kPhysModePackOffTrack;
    // Clear the race state and put past event times well before the start.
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
    asleep = (GetPhysicsFlags() & 0x800) && body->def.type != kCarPlayer;
    wasAirborne = 0;
    memset(&now, 0, sizeof(now));
    now.state = deity->State();
    pitBlend = 0.0f;
    pass.nudge = 0.0f;
    pass.lastNudge = 0.0f;
    pass.nudgeDecay = 1.0f;
    pass.nudgeTime = 0.0f;
    pass.hold = 0;
    lineSpeed = Mph(10.0f);
    startBlend = 6.0f;
    // Unused: the start record's ai_settings is always 0 (respawn.h), so this speed_factor is never applied.
    if (body->block.ai_settings) {
        SetAISpeedFactor(index, body->block.ai_settings->GetFloat("speed_factor", 1.0f));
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
    // In retail builds, clear avoidance, tailing, wander, and passing state explicitly.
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
        ResetAvoidanceSides(avoid);
        avoid.lo = 0.0f;
        avoid.laneLo = 0.0f;
        avoid.hi = 0.0f;
        avoid.laneHi = 0.0f;
        tail.valid = 0;
        tail.count = 0;
        *f = 0;
    }
    // Attach player cars to the lines and reset the follower position if takeover requires it.
    if (body->def.type == kCarPlayer) {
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
            ResetCenterLinePosition(index);
        }
    }
    // Refresh the line position and point both ends of the tuning blend at the current settings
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

// The off-road check calls this stub without recording an event.
void LogAiDriverEvent(AIDriver* d, const char* why) {}

// Clamps throttle to 0..1, stores it in the AI controls and passes the same value to the car body.
void SetAiThrottle(AIDriver* driver, f32 throttle) {
    driver->ctl.throttle = Clamp(throttle, 0.0f, 1.0f);
    driver->body->SetThrottle(driver->ctl.throttle);
}

// Keeps just the sign bit for steering, throttle and passing comparisons, distinguishing the two zeros.
static inline s32 SignBit(f32 x) { return *(s32*)&x & 0x80000000; }
// Steps ctl.steer toward steer (at most 0.2 a call); grows steerDamp by 0.1 (while under 2) when body->SteerAmount()
// and ctl.steer differ in sign; scales ctl.steer by 1 - steerDamp (clamped 0..1), clamps it and sends it to the car.
void ApplySmoothedAiSteering(AIDriver* driver, f32 steer) {
    f32 steer_delta = Clamp(steer - driver->ctl.steer, -0.2f, 0.2f);
    driver->ctl.steer += steer_delta;
    if (driver->steerDamp < 2.0f && SignBit(driver->body->SteerAmount()) != SignBit(driver->ctl.steer)) {
        driver->steerDamp += 0.1f;
    }
    f32 damping = Clamp(driver->steerDamp, 0.0f, 1.0f);
    driver->ctl.steer = driver->ctl.steer * (1.0f - damping);
    driver->ctl.steer = Clamp(driver->ctl.steer, -1.0f, 1.0f);
    driver->body->SetSteerInput(driver->ctl.steer);
}

// Clamps the brake request to 0..1 and writes the result to both the AI controls and the car body.
void SetAiBrakeInput(AIDriver* driver, f32 brake) {
    driver->ctl.brake = Clamp(brake, 0.0f, 1.0f);
    driver->body->SetBrake(driver->ctl.brake);
}

// AIDriver::Connect, UpdateAIDrivingConditions and UpdateAiCarControls set yaw
// damping here. kAiSteerDamp keeps it on even for a zero request.
void SetAiSteerDamping(AIDriver* driver, int on) {
    if ((driver->flags & kAiSteerDamp) || on) {
        driver->body->steerYawDamping = 1;
    } else {
        driver->body->steerYawDamping = 0;
    }
}




// Keeps times.lost, about the seconds spent off track; UpdateAiStuckState calls this every 128th update (about 4.3 s).
// Off track (15 mph or slower, or 60 m or more from the line, blended for 1.5 s after a line switch) it adds 254 /
// 59.94 (4.24 s), but a total of 8 or more first respawns the car and clears it: from zero, the third bad check in a
// row respawns. On track it takes the same amount off, down to zero. While loading it sets kAiNoLostTime, which counts
// the car as on track and is not cleared here.
void UpdateAiLostTime(AIDriver* driver) {
    if (IsLoadingWaiting()) {
        driver->flags |= kAiNoLostTime;
    }
    int ok = 1;
    f32 lateral_limit = 60.0f;
    f32 lost_limit = 8.0f;
    if (!(driver->flags & kAiNoLostTime)) {
        ok = driver->body->speed > Mph(15.0f);
        if (ok) {
            f32 dt = driver->now.time - driver->lines.switchTime;
            f32 v;
            int blend = dt < 1.5f;
            const CenterLine& cur = driver->lines.cur;
            if (blend) {
                f32 fraction = dt / 1.5f;
                const CenterLine& prev = driver->lines.prev;
                f32 current = SumProd(cur.dir.y, cur.off.x, -cur.dir.x, cur.off.y);
                f32 previous = SumProd(prev.dir.y, prev.off.x, -prev.dir.x, prev.off.y);
                v = Lerp(previous, current, fraction);
            } else {
                v = SumProd(cur.dir.y, cur.off.x, -cur.dir.x, cur.off.y);
            }
            ok = FAbs(v) < lateral_limit;
        }
        if (!ok && driver->times.lost >= lost_limit) {
            GetGameMode()->RespawnCar(driver->index);
            driver->times.lost = 0.0f;
        }
    }
    if (!ok) {
        driver->times.lost += 254.0f / kFramesPerSecond;
    } else {
        f32 v = driver->times.lost - 254.0f / kFramesPerSecond;
        driver->times.lost = MaxF(v, 0.0f);
    }
}

void TryPitAiCar(AIDriver* driver, const char* why);

// Mirrors now.state->impaired in held; while impaired, sleeps, tries to pit or restores the car by gAiDisabledMode
// and calls deity->Impair(-1), noting when it began in times.held (-1 otherwise).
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
            driver->body->RestoreDamage();
            break;
        case 1:
            if (!(driver->flags & kAiNoPit)) {
                TryPitAiCar(driver, "disabled");
            }
            break;
        case 0:
            driver->Sleep();
            break;
        }
        driver->deity->Impair(-1);
    } else {
        driver->times.held = -1.0f;
    }
}


// Starts a pit stop unless one is under way: pitStep 1, and pitLine now.trackHalf plus half gAiCarWidth (negated
// when turn is 1), which BlendAiToPitLine steers toward. TryPitAiCar calls it.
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

// Calls StartAiPit for any non-player car. A player car must be in
// the finished AI mode before it gets the same call.
void TryPitAiCar(AIDriver* driver, const char* why) {
    if (driver->body->def.type == kCarPlayer) {
        if (driver->now.state->mode == kAiModeFinished) {
            StartAiPit(driver);
        }
    } else {
        StartAiPit(driver);
    }
}

// Blends from one tuning value to the next with a clamped fraction of elapsed time over onT.
static inline f32 Blend(AIDriver* driver, f32 from, f32 to, AITune* tune) {
    return LerpClamped(from, to, (driver->now.time - driver->tuning.start) / tune->onT);
}

// Blends tuning.cur's passout, moveout, pushSens, lookahead and checks toward the tuning AIExceptions::Find gives for
// now.travel, over that tuning's onT from when it last changed. RefreshAiDrivingState calls it.
void UpdateAIExceptionBlend(AIDriver* driver) {
    AITune* e = driver->line->exc.Find(driver->now.travel);
    if (e != driver->tuning.to) {
        driver->tuning.from = driver->tuning.to;
        driver->tuning.to = e;
        driver->tuning.start = driver->now.time;
    }
    driver->tuning.cur.passout =
        Blend(driver, driver->tuning.from->passout, driver->tuning.to->passout, driver->tuning.to);
    driver->tuning.cur.moveout =
        Blend(driver, driver->tuning.from->moveout, driver->tuning.to->moveout, driver->tuning.to);
    driver->tuning.cur.pushSens =
        Blend(driver, driver->tuning.from->pushSens, driver->tuning.to->pushSens, driver->tuning.to);
    driver->tuning.cur.lookahead =
        Blend(driver, driver->tuning.from->lookahead, driver->tuning.to->lookahead, driver->tuning.to);
    driver->tuning.cur.checks =
        Blend(driver, driver->tuning.from->checks, driver->tuning.to->checks, driver->tuning.to);
}

void UpdateAiDriverFlag(AIDriver* driver);
void UpdateAiLineState(AIDriver* driver);

// First step of UpdateAiDrivers for each AI car it updates, asleep ones and all under IsPhysicsFrozen() too: mode,
// now.speed and now.time, the line state (awake ones only) and tuning blend; clears onOffsetLine and the aim.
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



// Target lateral offset: the lane blend (plus the wander), scaled by the temperance (GetAITemperance), pushed back
// when the car is over the lane edge and finally clamped to the track width. Its one caller passes steer 0, so the
// lane push and the clamp never run.
f32 GetAiSideOffset(AIDriver* driver, f32 curvature, int steer) {
    f32 orbitWander;
    f32 out = 0.0f;
    driver->wander.cur = LerpClamped(driver->wander.start, driver->wander.tgt,
                                     (driver->now.time - driver->wander.t0) / driver->wander.dur);
    f32 k = GetOrbitWanderBlend(driver->index, &orbitWander);
    driver->wander.cur = Lerp(driver->wander.cur, orbitWander, k);
    f32 moveout = gAiMoveoutFactor * (5.0f * gAiCarWidth * driver->tuning.cur.moveout);
    f32 yellowMoveout = 1.5f * gAiCarWidth * gAiYellowMoveoutFactor;
    f32 temperance = GetAITemperance(curvature, driver->line_length);
    int calm = IsCalm(driver);
    f32 gain;
    if (calm) {
        gain = temperance * moveout;
    } else {
        gain = temperance * yellowMoveout;
    }
    f32 push = 0.0f;
    if (steer && driver->aim.valid) {
        f32 x = driver->aim.offset;
        f32 over = gain / 2.0f + AbsFloat(x) - driver->now.laneHalf;
        over = MaxF(over, 0.0f);
        f32 sign = x > 0.0f ? 1.0f : -1.0f;
        push = -sign * over;
    }
    f32 bias = driver->pass.nudge;
    f32 lim[2] = {0.0f, 0.0f};
    out += push + driver->wander.cur * gain;
    out += bias * driver->tuning.cur.passout;
    if (steer) {
        if ((f32)__fabs(driver->now.lateral) < 2.0f + driver->now.trackHalf) {
            f32 width = driver->now.laneHalf;
            f32 position = driver->aim.offset;
            lim[1] = width - position;
            lim[0] = -width - position;
            f32 r = MinF(lim[1], out);
            out = MaxF(r, lim[0]);
        } else {
            out = 0.0f;
        }
    }
    driver->wander.offset = out;
    return driver->wander.offset;
}


// Interpolates only x, y and speed, using the same factor for all three.
void LerpAiTarget(AIDriver* d, AITarget* out, AITarget* a, AITarget* b, f32 t) {
    V2 c = V2C(Lerp(a->x, b->x, t), Lerp(a->y, b->y, t));
    out->x = c.x;
    out->y = c.y;
    out->speed = Lerp(a->speed, b->speed, t);
}

// Eases from a to b and back over each period p of x (a at whole periods, b half way); ComputeAiGridTarget's speed
// wobble uses it.
f32 PingPongSmoothStep(f32 a, f32 b, f32 p, f32 x) {
    f32 s;
    x = (f32)fmod(x, p);
    if (x > p / 2.0f) {
        x = p - x;
    }
    f32 t = x / (p / 2.0f);
    s = Ease(t);
    return Lerp(a, b, s);
}


class CenterLine;

void ComputeAiTargetLine(AIDriver* driver, AITarget* target, f32 curvature);


// The speed bonus toward another car: n . (a - b). A template.
template <class V>
f32 DotDiff(const V* n, const V* a, const V* b) {
    V v;
    SubtractVec3(&v, *a, *b);
    return PSVECDotProduct(n, &v);
}

// The grid (mode 1) target: the line target moved grid.lane sideways, at the pit speed paced on grid.ahead (or,
// with none, another such car), plus a per-car wobble; then deity->GetGridTarget.
void ComputeAiGridTarget(AIDriver* driver, AITarget* target, f32 curvature) {
    ComputeAiTargetLine(driver, target, curvature);
    DState* g = driver->now.state;
    f32 grid_lane = g->grid.lane;
    target->x = target->x + driver->drive.lineSide.x * grid_lane;
    target->y = target->y + driver->drive.lineSide.y * grid_lane;
    f32 speed = GetAiPitSpeed();
    // Unused: flag 0x400 is gone before the first tick (physics.cpp GetPhysicsFlags), so this 7 s ramp up from 0 after
    // the green flag never runs in any mode.
    if (GetPhysicsFlags() & 0x400) {
        f32 now = gPhysicsTime;
        speed = LerpRange(0.0f, 7.0f, 0.0f, speed, now - GetGreenFlagTime());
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
                RigidBody* other = r->Car();
                target->speed =
                    target->speed + DotDiff<ValVec3>(&driver->body->mtx.rot.z, &other->mtx.pos, &car->mtx.pos);
                break;
            }
        }
    } else {
        f32 gap = Ft(2.0f) + (gAiCarLength + GetAiCarHalfLength());
        f32 dist = PSVECDistance(&g->grid.ahead->mtx.pos, &driver->body->mtx.pos);
        if (dist > gap) {
            target->speed = LerpRange(gap, 2.0f * gap, speed, Mph(10.0f) + speed, dist);
        } else {
            f32 lo = speed - Mph(10.0f);
            lo = MaxF(0.0f, lo);
            f32 k = Clamp((dist - (Ft(2.0f) + gAiCarLength)) / (gap - (Ft(2.0f) + gAiCarLength)), 0.0f, 1.0f);
            target->speed = Lerp(lo, speed, k);
        }
    }
    target->speed =
        target->speed + PingPongSmoothStep(-Mph(2.0f), Mph(2.0f), 5.0f, driver->now.time + 1.72f * driver->index);
    target->lookaheadTime = 0.7f;
    if (driver->body->link == 0) {
        target->speed = 0.0f;
        driver->flags |= kAiNoLostTime;
    }
    driver->deity->GetGridTarget(target, &target->speed, &driver->flags);
    driver->flags |= kAiNoTurbo | kAiSteerDamp | kAiNoPass | kAiNoFollow;
}


// Runs but does nothing: returns race skill times a shared speed setting that stays at 1. Outside Crush the AI
// resets each truck's race skill to 1 as well. Crush replaces the target speed calculated with that skill.
f32 GetAiDriverSkill(AIDriver* driver) { return GetAiRaceSkill(driver->index); }

f32 CalculateAiLookaheadTime(f32 curvature, f32 a, f32 b, f32 len);
f32 GetAiSideOffset(AIDriver* driver, f32 curvature, int steer);
f32 GetAiDriverSkill(AIDriver* driver);


// The line point after a position.
static inline const IdealPoint* NextPoint(const ILPos* position) { return position->seg->next; }

// Samples track curvature ahead of the car on its current ideal line.
static inline f32 InitialLineCurvature(AIDriver* driver, LineInfo* prm) {
    ILPos point;
    driver->ideal->SampleAhead(prm->params.curvDist + prm->params.curvT * driver->now.speed, 0, 0, 0, &point);
    return Lerp(point.seg->curvature, NextPoint(&point)->curvature, point.t);
}

// Sets target->lookaheadTime from the line's curvature and returns the lookahead distance (at least params.minDist).
static inline f32 InitialTargetDistance(AIDriver* driver, AITarget* target) {
    LineInfo* prm = driver->line;
    f32 curvature = InitialLineCurvature(driver, prm);
    target->lookaheadTime = driver->tuning.cur.lookahead * CalculateAiLookaheadTime(curvature, prm->params.minT,
                                                 prm->params.maxT, driver->ideal->GetLine()->Length(3));
    f32 ahead = target->lookaheadTime * driver->now.speed;
    ahead = MaxF(driver->line->params.minDist, ahead);
    return ahead;
}
// Samples line position, speed and lateral offset without a transition blend.

static inline void QueryLinePositionSpeedAndOffset(CenterLine* follower, f32 ahead, V2* pos, f32* speed,
                                                   f32* lateral_offset) {
    ILPos point;
    follower->SampleAhead(ahead, pos, 0, speed, &point);
    *lateral_offset = Lerp(point.seg->lateral_offset, NextPoint(&point)->lateral_offset, point.t);
}

// Samples both the previous and current ideal lines during a line transition.
inline void AIDriver::QueryTransitionTargets(f32 ahead, f32 at,
                                             V2* prev_pos, V2* prev_dir, ILPos* prev_il,
                                             V2* cur_pos, V2* cur_dir, ILPos* cur_il, f32* speed, V2* pos) {
    f32 speedValues[2];
    lines.prev.SampleAhead(ahead, prev_pos, prev_dir, &speedValues[0], prev_il);
    lines.cur.SampleAhead(ahead, cur_pos, cur_dir, &speedValues[1], cur_il);
    if (speed) {
        f32 next = speedValues[1];
        f32 t = AiRamp(at, lines.switchTime, 1.5f);
        *speed = speedValues[0] + t * (next - speedValues[0]);
    }
    if (pos) {
        *pos = LerpV2(*prev_pos, *cur_pos, AiRamp(at, lines.switchTime, 1.5f));
    }
}

// Samples the line at distance ahead for pos, speed and lateral_offset: lines.cur, blended in from lines.prev over
// the 1.5 s after lines.switchTime.
inline void AIDriver::TargetLineAhead(f32 ahead, V2* pos, f32* speed, f32* lateral_offset) {
    f32 at = now.time;
    int blend = at - lines.switchTime < 1.5f;
    if (blend) {
        ILPos prev_il;
        ILPos cur_il;
        V2 prev_pos;
        V2 cur_pos;
        V2 prev_dir;
        V2 cur_dir;
        QueryTransitionTargets(ahead, at, &prev_pos, &prev_dir, &prev_il, &cur_pos, &cur_dir, &cur_il, speed, pos);
        if (lateral_offset) {
            // The same new-sample/old-sample blend as ComputeAiDriveTarget.
            f32 k = AiRamp(at, lines.switchTime, 1.5f);
            IdealPoint* newPoint = cur_il.seg;
            IdealPoint* oldPoint = prev_il.seg;
            IdealPoint* newNext = newPoint->next;
            f32 new_offset = Lerp(newPoint->lateral_offset, newNext->lateral_offset, cur_il.t);
            f32 old_offset = Lerp(oldPoint->lateral_offset, NextPoint(&prev_il)->lateral_offset, prev_il.t);
            *lateral_offset = Lerp(old_offset, new_offset, k);
        }
    } else if (lateral_offset) {
        QueryLinePositionSpeedAndOffset(&lines.cur, ahead, pos, speed, lateral_offset);
    } else {
        lines.cur.SampleAhead(ahead, pos, 0, speed, 0);
    }
}
// Returns the longitudinal distance between two cars from their pair record.
static inline f32 RelativeForwardDistance(Pair* pair, int car) {
    V2 rel;
    pair->GetRelativePos(car, &rel);
    return rel.y;
}

// Debug chase mode: overrides the AI target to track the rival car ahead.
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
                target->speed = MaxF(v, Mph(10.0f));
            }
        }
    }
}

// The bend ahead and the truck's speed help set how far along the racing line to look. The AI saves the aim
// point that far ahead and samples the speed 65% of the way along that distance. The AI then shifts the target
// sideways. After the truck finishes, the AI also eases the speed down. The event gets the resulting target.
// Crush replaces both point and speed.
// Runs but does nothing: multiplying the sampled speed by race skill, and slowing an impaired truck. Outside Crush
// the skill is 1 and no truck gets impaired. Crush supplies its own speed.
// Unused: the debug chase would adjust the target for a nearby rival. The game never enables the chase.
void ComputeAiTargetLine(AIDriver* driver, AITarget* target, f32 curvature) {
    f32 ahead = InitialTargetDistance(driver, target);
    driver->TargetLineAhead(ahead, target, &target->speed, &driver->aim.offset);
    driver->aim.pos = *target;
    driver->aim.valid = 1;
    driver->TargetLineAhead(0.65f * ahead, 0, &target->speed, 0);
    target->speed = target->speed * GetAiDriverSkill(driver);
    if (driver->held) {
        target->speed =
            target->speed *
            Lerp(1.0f, 0.8f, LerpRange(driver->times.held, driver->times.held + 10.0f, 0.0f, 1.0f, driver->now.time));
    }
    f32 side = GetAiSideOffset(driver, curvature, 0);
    target->x += driver->drive.lineSide.x * side;
    target->y = target->y + driver->drive.lineSide.y * side;
    if (driver->mode == kAiModeFinished) {
        target->speed = target->speed * LerpRange(driver->times.finish_time, driver->times.finish_time + 12.0f, 1.0f,
                                                  0.7f, driver->now.time);
    }
    if (DbgFlag(0x20)) {
        ChaseLineTargets(driver, target);
    }
    driver->deity->GetDriveTarget(target, &target->speed, &driver->flags);
}

// Computes the target line, then adds lineSide scaled by startLane to the target position.
void ComputeAiOffsetTargetLine(AIDriver* driver, AITarget* target, f32 curvature) {
    ComputeAiTargetLine(driver, target, curvature);
    f32 lane_offset = driver->startLane;
    target->x = target->x + driver->drive.lineSide.x * lane_offset;
    target->y = target->y + driver->drive.lineSide.y * lane_offset;
}

void BlendAiToPitLine(AIDriver* driver, V2* target_pos);
void UpdateAiPass(AIDriver* driver, AITarget* target);
void ApplyAiSideClearance(AIDriver* driver, AITarget* target);
void SteerAroundFollowedCar(AIDriver* driver, AITarget* target);
void SteerAIAroundObstacles(AIDriver* driver, V2* target_pos);

// Builds the drive target: the grid target in mode 1, else the line target (eased in from the startLane offset
// after a start), then the pit-line blend, passing, side clearance and steering around the followed car and obstacles.
void ComputeAiDriveTarget(AIDriver* driver, AITarget* target) {
    driver->flags = 0;
    f32 dt = driver->now.time - driver->lines.switchTime;
    f32 curvature;
    bool blend = dt < 1.5f;
    if (blend) {
        f32 k = dt / 1.5f;
        IdealPoint* a = driver->lines.cur.il.seg;
        IdealPoint* b = driver->lines.prev.il.seg;
        IdealPoint* an = a->next;
        IdealPoint* bn = b->next;
        f32 va = Lerp(a->curvature, an->curvature, driver->lines.cur.il.t);
        f32 vb = Lerp(b->curvature, bn->curvature, driver->lines.prev.il.t);
        curvature = Lerp(vb, va, k);
    } else {
        IdealPoint* a = driver->lines.cur.il.seg;
        curvature = Lerp(a->curvature, a->next->curvature, driver->lines.cur.il.t);
    }
    if (driver->mode == kAiModeGrid) {
        ComputeAiGridTarget(driver, target, curvature);
    } else {
        ComputeAiTargetLine(driver, target, curvature);
        if (driver->now.time - driver->times.start < driver->startBlend) {
            AITarget tmp = *target;
            ComputeAiOffsetTargetLine(driver, &tmp, curvature);
            f32 k = (driver->now.time - driver->times.start) / driver->startBlend;
            LerpAiTarget(driver, target, &tmp, target, Sq(k));
        }
    }
    BlendAiToPitLine(driver, target);
    driver->lineSpeed = target->speed;
    UpdateAiPass(driver, target);
    ApplyAiSideClearance(driver, target);
    SteerAroundFollowedCar(driver, target);
    SteerAIAroundObstacles(driver, target);
    if (GetOrbitPark(driver->index)) {
        driver->flags |= kAiNoThrottle | kAiNoLostTime;
    }
}

// Builds drive.target (ComputeAiDriveTarget), turns it into the car's local x-z (x across, y ahead) and keeps its
// direction, normalised, in drive.dir; UpdateAiDriveTargetForState runs it in step 0.
void UpdateAiDriveTarget(AIDriver* driver) {
    ComputeAiDriveTarget(driver, &driver->drive.target);
    ToAiCarLocalXZ(driver, &driver->drive.target);
    f32 x = driver->drive.target.x;
    f32 y = driver->drive.target.y;
    driver->drive.dir.x = x;
    driver->drive.dir.y = y;
    f32 l = (f32)sqrt(Len2(x, y));
    l = MaxF(0.01f, l);
    f32 inv = 1.0f / l;
    ScaleVector2f(&driver->drive.dir, &driver->drive.dir, inv);
}

// Applies two steps of steering damping decay before the active driver checks for a recent bump.
void DecayAiSteerDamp(AIDriver* driver) { driver->steerDamp *= 0.97f * 0.97f; }

// Follows now.state->mode into mode: entering 0 notes the start (times.start, startLane), entering 3 the finish
// (finish_time, finish_side); any mode but 0, 1 and 3 panics.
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
void LogAiDriverState(AIDriver* d, const char* why);

// Starts a pending spinout on wheel contact. Damage and off-road calls go to empty helpers. The latter needs
// absolute lateral offset above 1 + trackHalf and kAiNoOffroadLog clear. Repicks the side wander when it is due, and
// turns steer damping on with kAiSteerDamp or more than one second since the last bump, else off. Pit step 1
// advances within two feet of the pit line and step 2 sleeps below 1 mph. Records airborne_start on takeoff.
void UpdateAIDrivingConditions(AIDriver* driver) {
    if (driver->spinout_pending && driver->body->groundedWheels > 0) {
        driver->spinout_pending = 0;
        driver->body->StartSpinout();
    }
    if (!(FAbs(driver->body->damage) <= FLT_EPSILON)) {
        LogAiDriverState(driver, "i am damaged");
    }
    PickAiSideOffset(driver, 0.0f);
    SetAiSteerDamping(driver, driver->now.time - driver->times.bumped > 1.0f);
    switch (driver->pitStep) {
    case 1:
    {
        f32 off = driver->pitLine;
        if (FAbs(driver->now.lateral - off) < Ft(2.0f)) {
            driver->pitStep = 2;
        }
        break;
    }
    case 2:
        if (driver->now.speed < Mph(1.0f)) {
            driver->Sleep();
        }
        break;
    }
    if ((f32)__fabs(driver->now.lateral) > 1.0f + driver->now.trackHalf && !(driver->flags & kAiNoOffroadLog)) {
        LogAiDriverEvent(driver, "offroad");
    }
    int z = driver->body->groundedWheels == 0;
    if (z && !driver->wasAirborne) {
        driver->times.airborne_start = driver->now.time;
    }
    driver->wasAirborne = z;
}


// Once wander.next passes (or with a side_hint), starts a new wander from wander.cur to a random tgt, signed as
// side_hint, and picks the next time; kEventZone events zero start and tgt instead.
void PickAiSideOffset(AIDriver* driver, f32 side_hint) {
    static f32 sAiWanderTiming[9] = {5.0f, 15.0f, 4.0f, 1.0f, 1.5f, 0.9f, 0.3f, 0.8f, 0.4f};
    if (!(driver->wander.next < driver->now.time) && side_hint == 0.0f) {
        return;
    }
    bool wanderOn = GetPhysicsRaceOpts()->type != kEventZone;
    if (wanderOn) {
        int onGrid = driver->mode == kAiModeGrid;
        f32* tbl;
        if (onGrid) {
            tbl = sAiWanderTiming + 3;
        } else {
            tbl = sAiWanderTiming;
        }
        driver->wander.t0 = driver->now.time;
        driver->wander.next = GetRandomFloatInRange(3, tbl[0], tbl[1]);
        if (!onGrid) {
            driver->wander.next *= gAiMoveoutTimerFactor;
        }
        f32 current = driver->wander.cur;
        f32 next = driver->wander.next;
        f32 now = driver->now.time;
        next += now;
        driver->wander.start = current;
        driver->wander.next = next;
        driver->wander.dur = tbl[2];
        if (onGrid) {
            driver->wander.tgt = GetRandomFloatInRange(3, -0.5f, 0.5f);  // stream 3: race-seeded RNG (AI, orbit, etc.)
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

// Every 128th tick checks the lost and disabled states. A car under 15 mph with stuck over 100 resets stuck to -200
// and starts stuck recovery (step 1), or pitStep 2 when pitting; else stuck decays.
void UpdateAiStuckState(AIDriver* driver) {
    if (!(driver->tick & 0x7F)) {
        UpdateAiLostTime(driver);
        UpdateAiDisabledState(driver);
    }
    if (driver->now.speed < Mph(15.0f) && driver->stuck > 100.0f) {
        driver->stuck = -200.0f;
        if (driver->pitStep == 0) {
            s32 m = driver->step;
            if (m != kAiStepStuck) {
                if (driver->nextStep == 2) {
                    driver->nextStep = m;
                    driver->step = kAiStepStuck;
                } else {
                    driver->step = kAiStepStuck;
                }
                driver->stepTime = driver->now.time;
            }
        } else {
            driver->pitStep = 2;
        }
    } else {
        driver->stuck *= 0.992f * 0.992f;
    }
    driver->tick++;
}

// True when the driver had a line and the car has moved onto a different line.
static inline bool LineChanged(AIDriver* driver, IdealLineRes* line) {
    return driver->lines.cur.line && driver->lines.cur.line != line;
}

// Copies deity->Line() into lines.cur (and line, line_length, turn); on a line change the old one goes to
// lines.prev, which keeps following the car's front for 1.5 s.
void UpdateAiLinePosition(AIDriver* driver, f32 at_time) {
    CenterLine* pos = driver->deity->Line();
    driver->line_length = pos->line->Length(3);
    driver->line = pos->line->blips;
    driver->turn = IdealPointTurnsCounterclockwise(pos->il.seg);
    CarBody* car = driver->body;
    bool changed = LineChanged(driver, pos->line);
    if (changed) {
        driver->lines.prev = driver->lines.cur;
        driver->lines.switchTime = gPhysicsTime;
    }
    driver->lines.cur = *pos;
    bool recent = at_time - driver->lines.switchTime < 1.5f;
    if (recent) {
        f32 s = car->front_extent_z;
        RVec3 p;
        AddScaledVec3(&p, car->world.pos, car->mtx.rot.z, s);
        V2C q;
        q.SetXZ(p);
        driver->lines.prev.Update(&q);
    }
}


// Re-anchors the AI on the ideal line: lane half-width and margin, track limits, the look-ahead point and
// the line direction there.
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
    int calm = IsCalm(driver);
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
    f32 lookaheadTime = 0.5f;
    f32 ahead = MAX(gAiCarLength, 0.3f * driver->now.speed);
    ILPos il;
    driver->ideal->SampleAhead(ahead, 0, 0, &driver->drive.line_speed_ahead, &il);
    driver->drive.follow_lookahead_time = lookaheadTime;
    driver->drive.ahead = il;
    if (driver->drive.ahead.seg->type == 3) {
        driver->drive.line_speed_ahead = 40.0f;
    }
    if (il.Valid()) {
        V2 pos;
        V2 dir;
        il.Pos(&pos);
        il.Dir(&dir);
        f32 inv = 1.0f / (f32)sqrt(Len2(dir.x, dir.y));
        ScaleVector2f(&dir, &dir, inv);
        driver->drive.linePos = pos;
        driver->drive.lineSide.x = dir.y;
        driver->drive.lineSide.y = -dir.x;
        driver->drive.lineDir = dir;
    }
}

// Neither the regular active update nor its damage check writes a driver log.
void LogAiDriverState(AIDriver* d, const char* why) {}

// Always scales target speed by the orbit factor. If the arena is over, also sets the 0x1150 bits.
void ApplyAiRaceSpeedPolicy(AIDriver* driver) {
    driver->drive.target.speed = driver->drive.target.speed * GetOrbitSpeedFactor(driver->index);
    if (IsArenaOver()) {
        driver->flags |= 0x1150;
    }
}


// Computes throttle, brake and direction for UpdateAiCarControls.
// A near-zero target speed returns full brake and no drive direction.
void CalculateThrottleBrakeSplit(f32* throttle, f32* brake, s32* sign, f32 target_speed, f32 current_speed,
                                 f32 response_time) {
    f32 acceleration = (Mph(3.0f) + (target_speed - current_speed)) / response_time;
    if ((f32)AbsD(target_speed) < 0.1f) {
        *brake = 1.0f;
        *throttle = 0.0f;
        *sign = 0;
        return;
    }
    if (AbsFloat(current_speed) < Mph(1.0f) || SignBit(acceleration) == SignBit(current_speed)) {
        *throttle = AbsFloat(acceleration) / (0.5f * kGravity);
        *brake = 0.0f;
    } else {
        *throttle = 0.0f;
        *brake = AbsFloat(acceleration) / (1.2f * kGravity);
    }
    *sign = target_speed > 0.0f ? 1 : -1;
}

// UpdateAiDrivers brakes a frozen or asleep AI car with zero
// throttle, steer, and boost, then sorts and deactivates it in proxer.
void IdleAiCar(AIDriver* driver) {
    driver->body->SetBrake(1.0f);
    driver->body->SetThrottle(0.0f);
    driver->body->SetSteerInput(0.0f);
    driver->body->SetBoostHeld(0);
    gProxerPtr->SortCar(driver->index);
    gProxerPtr->SetActive(driver->index, 0);
}

// On odd frames, connected drivers refresh speed and time and clear aim even when frozen or asleep.
void AiRefreshDrivingState(AIDriver* driver) { RefreshAiDrivingState(driver); }

// Logs the state, adds 2 / 59.94 times the speed to gAiDistanceAccumulator, marks the driver active in the proxer,
// decays the steer damping and runs the driving conditions and stuck state updates.
void UpdateActiveAiCar(AIDriver* driver) {
    LogAiDriverState(driver, 0);
    f32 v = driver->body->speed;
    gAiDistanceAccumulator += (2.0f * kFrameTime) * v;
    gProxerPtr->SetActive(driver->index, 1);
    DecayAiSteerDamp(driver);
    UpdateAIDrivingConditions(driver);
    UpdateAiStuckState(driver);
}

void ScanAiNearbyCars(AIDriver* driver);

// Scans active drivers for avoidance and passing before target selection. The follow budget is zero.
void AiScanNearby(AIDriver* driver) { ScanAiNearbyCars(driver); }

// Only step zero updates the drive target. A stuck driver keeps the
// current target through this part of the AI update.
void UpdateAiDriveTargetForState(AIDriver* driver) {
    switch (driver->step) {
    case 0:
        UpdateAiDriveTarget(driver);
        break;
    case kAiStepStuck:
        break;
    }
}

// The throw check counts a player body at the same place or farther back even under AI control.
int IsPCar(int car_index) { return gCarBodies[car_index]->type == 'PCAR'; }

// Checks for a player car from the supplied place through last place,
// including the car at the starting place.
int IsPlayerCarBehind(int place) {
    s32 n = GetRacerCount();
    for (; place <= n; place++) {
        if (IsPCar(GetCarIdByPlace(place - 1))) {
            return 1;
        }
    }
    return 0;
}

// On a throw of this car (AiCarThrown) with a 'PCAR' car at or behind its place: sets spinout_pending (a spinout once
// a wheel is on the ground) and, half the time, also spins out now with a torque of random sign about its x axis.
void ReactToAICarThrown(AIDriver* driver) {
    DeityBlob* p = driver->deity;
    if (IsPlayerCarBehind(p->State()->place)) {
        driver->spinout_pending = 1;
        if (RandomInt(3, 10) < 5) {
            driver->body->StartSpinout();
            f32 s = RandomInt(3, 2) ? -1.0f : 1.0f;
            CarBody* car = driver->body;
            f32 v = car->mass;
            f32 k = kFramesPerSecond * (1000.0f * v) * s;
            RVec3 torque;
            ScaleVector(&torque, car->mtx.rot.x, k);
            driver->body->AddTorque(torque);
        }
    }
}




// Steers the truck's attitude in the air (it returns at once with a wheel on the ground): when the ground is under a
// second away at its fall speed, level the truck against the ground's normal; higher up, pitch the nose by how hard it
// is steering and hold the roll input at zero.
void UpdateAiTruckAttitude(AIDriver* driver) {
    if (driver->body->groundedWheels != 0) {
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
    bool landingSoon = -h / vy < 1.0f;
    f32 gain = 5.0f;
    if (landingSoon) {
        f32 a = gain * PSVECDotProduct(&up, &driver->body->mtx.rot.z);
        a = MinF(1.0f, a);
        driver->body->SetPitchInput(MaxF(a, -1.0f));
        a = gain * PSVECDotProduct(&up, &driver->body->mtx.rot.x);
        a = MinF(1.0f, a);
        driver->body->SetRollInput(MaxF(a, -1.0f));
    } else {
        f32 a = gain * (driver->body->mtx.rot.z.y - LerpRange(0.0f, 1.0f, 0.7f, -0.4f, FAbs(driver->ctl.steer)));
        a = MinF(1.0f, a);
        driver->body->SetPitchInput(MaxF(a, -1.0f));
        driver->body->SetRollInput(0.0f);
    }
}

void UpdateAiCarControls(AIDriver* d);
void UpdateAiStuckRecovery(AIDriver* driver);

// Sets the car's controls for its step: UpdateAiCarControls and UpdateAiTruckAttitude in step 0, UpdateAiStuckRecovery
// in step 1 (kAiStepStuck); UpdateAiDrivers runs it for awake cars while IsPhysicsFrozen() is 0.
void UpdateAiControlsForState(AIDriver* driver) {
    switch (driver->step) {
    case 0:
        UpdateAiCarControls(driver);
        UpdateAiTruckAttitude(driver);
        break;
    case kAiStepStuck:
        UpdateAiStuckRecovery(driver);
        break;
    }
}

// Clears the follower count after the controls update. On an offset
// line f254 decays by two factors of 0.98. Otherwise it rises toward 1.
void FinishAiDriverUpdate(AIDriver* driver) {
    driver->talk.follower_count = 0;
    if (driver->onOffsetLine) {
        driver->f254 *= 0.98f * 0.98f;
        return;
    }
    f32 v = 0.01f + driver->f254;
    driver->f254 = MinF(1.0f, v);
}

// AI drivers gathered for one update pass.
struct CarList {
    s32 count;   // offset 0x0
    AIDriver* cars[kRaceCarSlots]; // offset 0x4
    // Appends connected drivers in slot order on odd frames, separating frozen or sleeping drivers from active ones.
    void Add(AIDriver* driver) { cars[count++] = driver; }
};

// Updates every active AI driver: paused or asleep ones are refreshed and idled (full brake, no throttle or steering,
// out of the proxer); the rest run the full pipeline. The v48 loop never runs: nothing adds to gAiDriverList.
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
    for (i = 0; i < kRaceCarSlots; i++) {
        driver = gAiDrivers[i];
        if (driver && IsAiUpdateFrame(i) && driver->connected) {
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

// Backs a stuck car out (step 1), while both rear wheels are on the ground: for the first 0.1 s a strong backward
// push, and until 1 s it steers from the drive direction in reverse gear, brake off; under 10 mph full throttle,
// the clutch out and a smaller backward push. Case 0 falls through into case 1. After 1 s it moves on to nextStep.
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
        ScaleVec(&reverse_force, &car->world.rot.z, -Lbf(10000.0f));
        driver->Body()->AddForceAt(reverse_force, driver->body->world.pos);
    }
    case 1: {
        V2 v;
        v.x = 0.0f;
        v.y = 1.0f;
        f32 s = -Dot2D(v.y, -v.x, driver->drive.dir.x, driver->drive.dir.y);
        s = Clamp(s, -1.0f, 1.0f);
        driver->body->SetSteerInput(s);
        driver->body->RequestGear(-1);
        driver->body->SetBrake(0.0f);
        driver->body->SetClutchEngagement(1.0f);
        if (FAbs(driver->now.speed) < Mph(10.0f)) {
            driver->body->SetThrottle(1.0f);
        }
        if (driver->now.speed < Mph(10.0f)) {
            driver->body->SetClutchEngagement(0.0f);
            CarBody* car = driver->body;
            RVec3 low_speed_force;
            ScaleVec(&low_speed_force, &car->world.rot.z, -Lbf(7000.0f));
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

// Rejects a NaN pass timer before the finite check. Neither ordinary timer assignment produces one.
static inline int IsNan(f32 x) { return isnan(x); }
// Also rejects infinite times. The usual zero and minus one both leave the random delay unused.
static inline int IsFinite(f32 x) { return isfinite(x); }

// Run first by ScanAiNearbyCars, before it clears the side cars: multiplies pass.nudge by nudgeDecay, and by 0.81 more
// when the last scan found a side car with avoid.x on the nudge's side; records lastNudge.
void DecayAiPassNudge(AIDriver* driver) {
    driver->pass.nudge *= driver->pass.nudgeDecay;
    int any = driver->avoid.right.valid || driver->avoid.left.valid;
    if (any) {
        if (SignBit(driver->avoid.x) == SignBit(driver->pass.nudge)) {
            driver->pass.nudge *= 0.9f * 0.9f;
        }
    }
    if ((f32)AbsD(driver->pass.nudge) < (f32)AbsD(driver->pass.lastNudge)) {
        f32 t = driver->pass.nudgeTime;
        int ok = !IsNan(t) && IsFinite(t);
        if (!ok) {
            driver->pass.nudgeTime =
                driver->now.time + GetRandomFloatInRange(3, gAiPassHysteresisMin, gAiPassHysteresisMax);
        }
    }
    driver->pass.lastNudge = driver->pass.nudge;
}

int CheckFollowTarget(AIDriver* driver, const NearCar* nearby_car);
int ConsiderAvoidTarget(AIDriver* driver, const NearCar* nearby_car);
int ConsiderPassTarget(AIDriver* driver, const NearCar* nearby_car);

// How many nearby cars each check may react to per scan. The follow budget is 0, so CheckFollowTarget never runs.
struct NearBudget {
    // Close pairs the avoid check may act on in one scan; starts at 4 and never falls (ConsiderAvoidTarget returns 0).
    s32 avoid;
    // Cars CheckFollowTarget may take; the budget starts at 0, so it is never called.
    s32 follow;
    // Cars the pass check may act on in one scan; starts at 8.
    s32 pass;
};

static const NearBudget kNearBudget = {4, 0, 8};

// Resets the avoidance state and runs the nearby cars (closest first) through the avoid / pass / follow
// checks, each with its own budget.
void ScanAiNearbyCars(AIDriver* driver) {
    DecayAiPassNudge(driver);
    f32 half = driver->now.laneHalf;
    driver->avoid.left.valid = 0;
    driver->avoid.right.valid = 0;
    driver->tail.valid = 0;
    driver->tail.count = 0;
    ResetAvoidanceSides(driver->avoid);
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
            if (budget.pass > 0 && ConsiderPassTarget(driver, &nearby_car)) {
                budget.pass--;
            }
            if (budget.follow > 0 && CheckFollowTarget(driver, &nearby_car)) {
                budget.follow--;
            }
        }
    }
}

// ApplyAiSideClearance tests the avoided car's slot here. Returns 1
// for an empty slot or a disconnected driver, otherwise 0.
int IsAiCarDisconnected(int car) {
    AIDriver* driver = gAiDrivers[car];
    int r = 1;
    if (driver && driver->connected) {
        r = 0;
    }
    return r;
}

// For a close car, with the driver over 5 mph and flags & 1 clear, keeps the nearest within 2.1 car widths on each
// side in avoid.right or avoid.left; counts it on its side either way. Returns 0.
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
    if (!(driver->flags & kAiNoDodge) && fast && near) {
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

// While in the pit steps (pitStep set, mode not 1): pitBlend grows by 0.5 / 59.94 per call and target_pos moves
// toward the point pitLine to the side of the line position, by that blend.
void BlendAiToPitLine(AIDriver* driver, V2* target_pos) {
    if (driver->pitStep && driver->mode != kAiModeGrid) {
        driver->pitBlend += 0.5f * kFrameTime;
        f32 k = driver->pitBlend;
        f32 off = driver->pitLine;
        V2 tgt;
        AddScaled(&tgt, &driver->drive.linePos, off, &driver->drive.lineSide);
        *target_pos = LerpV2(*target_pos, tgt, k);
    }
}

f32 DotVec2Difference(const V2* n, const V2* a, const V2* b);


// Above 10 mph, asks FindAIObstacleGap for a gap point (with Orbit's suicide flag it aims at obstacles instead). A
// gap replaces target_pos, obstacle_offset keeps its shift along the car's x (sideways) axis, kAiNoTurbo is set, and
// kAiNoThrottle over 40 m/s (90 mph). The noted time is now, capped at the old one plus 4 frames, then raised to
// now - 0.9 s: a lone gap leaves no fade, and gaps on each update catch it up. With no gap, until 0.9 s past the
// noted time target_pos still shifts by obstacle_offset, fading to zero.
void SteerAIAroundObstacles(AIDriver* driver, V2* target_pos) {
    if (driver->now.speed > Mph(10.0f)) {
        s32 o = GetOrbitSuicide(driver->index);
        CarBody* car = driver->body;
        V2 hit;
        V2C side;
        side.SetXZ(car->world.rot.x);
        f32 l = (f32)sqrt(Len2(side.x, side.y));
        l = MaxF(0.01f, l);
        f32 inv = 1.0f / l;
        ScaleVector2f(&side, &side, inv);
        if (FindAIObstacleGap(driver->body, &hit, 0, o)) {
            f32 t = driver->now.time;
            f32 lo = t - 0.9f;
            f32 hi = 4.0f * kFrameTime + driver->times.last_obstacle_time;
            t = MinF(t, hi);
            t = MaxF(t, lo);
            driver->times.last_obstacle_time = t;
            driver->obstacle_offset = DotVec2Difference(&side, &hit, target_pos);
            *target_pos = hit;
            if (driver->now.speed > 40.0f) {
                driver->flags |= kAiNoThrottle;
            }
            driver->flags |= kAiNoTurbo;
        } else {
            f32 dt = driver->now.time - driver->times.last_obstacle_time;
            if (dt < 0.9f) {
                f32 k = driver->obstacle_offset * (1.0f - dt / 0.9f);
                target_pos->x = target_pos->x + side.x * k;
                target_pos->y = target_pos->y + side.y * k;
            }
        }
    }
}

// n . (a - b) in two dimensions.
f32 DotVec2Difference(const V2* n, const V2* a, const V2* b) {
    return ProjectFromOrigin(n, a, b);
}

void CheckAiCrowdedSides(AIDriver* driver);

// Keeps the car between its neighbours: the left/right side hits narrow the allowed lateral band
// [avoid.lo, avoid.hi]; when the band closes the two cars negotiate who yields, then the car is pulled toward the band.
void ApplyAiSideClearance(AIDriver* driver, AITarget* target) {
    f32 diff = 0.0f;
    int decay = 1;
    int any = driver->avoid.right.valid || driver->avoid.left.valid;
    if (any) {
        CheckAiCrowdedSides(driver);
        if (driver->avoid.left.valid) {
            f32 c0 = driver->avoid.left.hit.rel.x;
            f32 v0 = driver->avoid.left.hit.vel.x;
            f32 relativeCenter = c0 + 0.5f * v0;
            f32 lo = (Ft(2.0f) + gAiCarWidth) + (driver->now.lateral + relativeCenter);
            driver->avoid.lo = MaxF(driver->avoid.lo, lo);
        }
        if (driver->avoid.right.valid) {
            // Projected lateral center of the neighbor car on the right.
            f32 c0 = driver->avoid.right.hit.rel.x;
            f32 v0 = driver->avoid.right.hit.vel.x;
            f32 relativeCenter = c0 + 0.5f * v0;
            f32 priorLimit = driver->avoid.hi;
            f32 hi = (driver->now.lateral + relativeCenter) - (Ft(2.0f) + gAiCarWidth);
            driver->avoid.hi = MinF(priorLimit, hi);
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
        // If the limits cross, collapse the band to one edge even when the yield request fails
        if (driver->avoid.hi < driver->avoid.lo) {
            int lcar;
            int which;
            u8 leftHit = driver->avoid.left.valid;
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
                driver->flags |= kAiNoThrottle;
            }
        }
        // Measure the error half a second ahead but apply the correction to the current lateral position
        f32 pos = driver->now.lateral + 0.5f * driver->now.latSpeed;
        if (pos < driver->avoid.lo) {
            diff = driver->avoid.lo - pos;
        } else if (pos > driver->avoid.hi) {
            diff = driver->avoid.hi - pos;
        }
        if (FAbs(diff) > 0.01f) {
            if (IsAiCarDisconnected(driver->avoid.car)) {
                driver->flags |= kAiNoThrottle;
                target->speed -= Mph(5.0f);
            }
            driver->avoid.line = driver->now.lateral + diff;
            driver->avoid.push = 0.0f;
            f32 t = FAbs(diff) / Ft(2.0f);
            t = Clamp(t, 0.0f, 1.0f);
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
        // Tests whether a line switch is less than 1.5 s old; the result is not used (line is driver either way).
        int blend = driver->now.time - driver->lines.switchTime < 1.5f;
        AIDriver* line = driver;
        if (blend) {
            line = driver;
        }
        f32 at = driver->avoid.line;
        driver->onOffsetLine = 1;
        V2 ex;
        V2 tgt;
        AddScaled(&tgt, &line->drive.linePos, at, &line->drive.lineSide);
        // The game copies the point here and never reads the copy.
        ex = tgt;
        static_cast<V2&>(*target) = LerpV2(*target, tgt, driver->avoid.weight);
    }
    if (decay) {
        driver->avoid.weight *= 0.99f * 0.99f;
    }
}

void ConsiderFollowTarget(AIDriver* driver, s32 id, f32 prediction_time, f32 predicted_side, f32 relative_speed);

// Unless flags & 2, passes a fast car (-vel.y over 10 mph, 5 for tail.car) near the lane, not rival, to
// ConsiderFollowTarget. Its one caller's follow budget (kNearBudget) is 0, so it never runs.
int CheckFollowTarget(AIDriver* driver, const NearCar* nearby_car) {
    int id;
    int r = 0;
    int same;
    int ok;
    f32 v;
    f32 dist;
    f32 lim;
    f32 w;
    if (driver->flags & kAiNoFollow) {
        return 0;
    }
    ok = 1;
    v = -nearby_car->vel.y;
    id = nearby_car->other;
    if (!(v > Mph(10.0f))) {
        same = id == driver->tail.car && v > Mph(5.0f);
        if (!same) {
            ok = 0;
        }
    }
    if (ok && id != driver->rival) {
        v = GetPredictedLineX(nearby_car);
        lim = driver->now.lateral + nearby_car->rel.x;
        w = 5.0f + driver->now.laneHalf;
        dist = MinF(AbsFloat(v), lim);
        if (dist < w) {
            ConsiderFollowTarget(driver, id, nearby_car->pair->time, v, nearby_car->vel.y);
            r = 1;
        }
    }
    return r;
}

// Counts a follow candidate in tail.count and, when tail is unset or prediction_time is sooner than tail.time,
// notes the time and fills tail with it (if the car has an ideal follower). Never runs: see kNearBudget.
void ConsiderFollowTarget(AIDriver* driver, s32 id, f32 prediction_time, f32 predicted_side, f32 relative_speed) {
    driver->tail.count++;
    int ok = 1;
    if (driver->tail.valid) {
        ok = driver->tail.time > prediction_time;
    }
    if (ok) {
        driver->tail.time = prediction_time;
        CarBody* car = GetRaceCarRec(id);
        V2C v;
        v.SetXZ(car->world.rot.z);
        IdealFollower* o = GetDeityCar(id)->Ideal();
        if (o) {
            driver->tail.valid = 1;
            f32 s = 1.1f * Dot2D(o->perp.x, o->perp.y, v.x, v.y);
            driver->tail.side = predicted_side;
            driver->tail.car = id;
            driver->tail.predicted_lateral = driver->now.lateral + driver->now.latSpeed * prediction_time;
            driver->tail.relSpeed = relative_speed;
            driver->tail.lateral_heading = s;
        }
    }
}

// Unused. The zero follow budget leaves tail.valid clear, so neither offset sign comparison runs.
static inline int SignDiffers(f32 a, f32 b) { return SignBit(a) != SignBit(b); }


// Following: while the driver tails another car (tail.valid), pick the side to pass on, ease the lateral line toward a
// point beside it and match its speed; then pull the target point toward the follow line by the follow weight,
// which fades out once the car is no longer close. The tail.valid branch never runs: nothing sets tail.valid.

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
            AIDriver* o = gAiDrivers[driver->tail.car];
            int mine = o && driver->index == o->tail.car;
            side = driver->tail.side;
            f32 off = side - driver->tail.predicted_lateral;
            f64 sideMagnitude = __fabs(side);
            f32 margin = 0.6f * (gAiCarWidth + w);
            int wide = (f32)sideMagnitude > driver->now.laneHalf - margin;
            if (wide && SignDiffers(off, side) && !mine) {
                off = side > 0.0f ? 1.0f : -1.0f;
            }
            int moved = driver->tail.car != driver->tail.lastCar || driver->tail.time > 1.1f;
            if (moved) {
                driver->tail.pass_side_offset = off;
            }
            f32 gap = Ft(3.0f) + 0.5f * (w + gAiCarWidth);
            if (FAbs(off) < gap) {
                int busy = driver->avoid.right.valid || driver->avoid.left.valid;
                if (busy && SignDiffers(off, driver->avoid.x)) {
                    RequestAIYield(driver, driver->avoid.car, 0);
                }
                f32 currentOffset = driver->drive.follow_lookahead_time;
                f32 dir = driver->tail.pass_side_offset > 0.0f ? 1.0f : -1.0f;
                f32 passLine = driver->tail.side - gap * dir;
                driver->tail.line = LerpRange(0.0f, driver->tail.time, driver->now.lateral, passLine, currentOffset);
                driver->tail.weight =
                    Lerp(driver->tail.weight, LerpRange(4.0f, 0.7f, 0.0f, 1.0f, driver->tail.time), 0.5f);
                if (!GetAiTalkFlag(driver, driver->tail.car)) {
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
    // Apply any follow weight above 0.05 before reducing it when fade is set.
    if (driver->tail.weight > 0.05f) {
        f32 at = driver->tail.line;
        driver->onOffsetLine = 1;
        V2 tgt;
        AddScaled(&tgt, &driver->drive.linePos, at, &driver->drive.lineSide);
        *(V2*)target = LerpV2(*target, tgt, driver->tail.weight);
    }
    if (fade) {
        driver->tail.weight *= 0.986f * 0.986f;
    }
}

void SetAiPassTarget(AIDriver* driver, const NearCar* nearby_car, f32 distance, f32 predicted_distance);

/* The other car has no AI driver or one that is not asleep. */
static inline bool IsAwake(int car) { return !gAiDrivers[car] || !gAiDrivers[car]->asleep; }

// Unless kAiNoPass: offers nearby_car to SetAiPassTarget and returns 1 when it is not a sleeping AI car, is over half a
// car length ahead, and k later (pass.prediction_time, 0.5 or 1) is predicted within 1.2 car widths sideways and from 5
// car lengths behind to 6 ahead. ScanAiNearbyCars calls it for the cars not close, until 8 have returned 1.
int ConsiderPassTarget(AIDriver* driver, const NearCar* nearby_car) {
    int r = 0;
    if (!(driver->flags & kAiNoPass)) {
        f32 hi = 1.2f * gAiCarWidth;
        f32 lim = gAiCarLength + 5.0f * gAiCarLength;
        f32 k = IsCalm(driver) ? 0.5f : 1.0f;
        f32 lateralVelocity = nearby_car->vel.x;
        f32 predictedSide = AddScaledF(nearby_car->rel.x, lateralVelocity, k);
        driver->pass.prediction_time = k;
        f32 predictedAhead = AddScaledF(nearby_car->rel.y, nearby_car->vel.y, k);
        bool ahead = nearby_car->rel.y > 0.5f * gAiCarLength;
        // predictedAhead must be strictly between five car lengths behind and six ahead.
        bool in_window = predictedAhead < lim && predictedAhead > -5.0f * gAiCarLength && ahead;
        bool aligned = FAbs(predictedSide) < hi;
        if (IsAwake(nearby_car->other) && in_window && aligned) {
            SetAiPassTarget(driver, nearby_car, nearby_car->rel.y, predictedAhead);
            r = 1;
        }
    }
    return r;
}

// Makes nearby_car the pass target unless this scan has one at a smaller distance (ConsiderPassTarget calls it).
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


// While passing: eases the target speed toward the other car's and the lookahead time toward the pass's prediction
// time, as the predicted gap (pass.nextDist) closes to one car length; then nudges the lateral offset away from it.
void UpdateAiPass(AIDriver* driver, AITarget* target) {
    if (driver->pass.hold > 0) {
        driver->pass.hold--;
    }
    if (driver->pass.valid) {
        if (driver->pass.car != driver->pass.lastCar) {
            driver->pass.nudgeDecay = GetRandomFloatInRange(3, gAiMinHangout, gAiMaxHangout);
            driver->pass.lastCar = driver->pass.car;
        }
        f32 hi = gAiCarLength + 0.8f * driver->tuning.cur.pushSens * gAiCarLength;
        f32 lo = gAiCarLength;
        bool ok = !driver->tail.valid || driver->tail.car != driver->pass.car;
        if (driver->pass.car != driver->rival && ok) {
            if ((f32)AbsD(driver->pass.side) < gAiPushLatSensitivity * gAiCarWidth) {
                // Ease the speed and the lookahead time towards the pass, by how far into the pass zone the car is.
                f32 target_speed = target->speed;
                driver->pass.speed = target->speed =
                    LerpRange(lo, hi, driver->pass.carSpeed, target_speed, driver->pass.nextDist);
                target->lookaheadTime =
                    LerpRange(lo, hi, driver->pass.prediction_time, target->lookaheadTime, driver->pass.nextDist);
                if (driver->avoid.right.valid) {
                    driver->pass.hold = 30;
                }
                // Nudge the lateral offset away from the other car, harder the more the wanted speed exceeds its speed.
                if (driver->pass.hold == 0 && driver->mode != kAiModeFinished) {
                    f32 top = 10.0f;
                    f32 span = top - 1.0f;
                    f32 lim = 4.0f * gAiCarWidth * gAiPushoutFactor;
                    f32 r = 1.0f + Clamp(span * ((target_speed - driver->pass.carSpeed) - Mph(30.0f)) / Mph(60.0f),
                                         0.0f, span);
                    int go = driver->pass.nudgeTime < 0.0f || driver->now.time > driver->pass.nudgeTime;
                    if (go) {
                        driver->pass.nudgeTime = -1.0f;
                        f32 side = driver->turn == 1 ? -1.0f : 1.0f;
                        f32 sgn = driver->pass.side - Ft(2.0f * side) > 0.0f ? 1.0f : -1.0f;
                        sgn = -sgn;
                        f32 p = driver->pass.nudge + 0.08f * r * sgn;
                        p = Clamp(p, -lim, lim);
                        driver->pass.nudge = p;
                    }
                }
            }
        }
    }
    driver->pass.f154 = 0;
}

// When this car and its side cars number more than (int)tuning.cur.checks, sets talk.liftTimer on the left car's AI
// driver if turn is 0, else on the right car's, when that side has one (ApplyAiSideClearance calls it).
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




// The AI driver's controls for its normal step: steer toward the target, or by its sideways offset with turbo off when
// it is not more than 1 m ahead; scale the target speed by Orbit's factor, cap it for passing, split pedals and gear
// (CalculateThrottleBrakeSplit); apply the grid launch, yield lifts, flag stops, hit braking and pit steps; the
// reverse-out push (4000 lbf times throttle); the turbo decision (above Orbit's throttle, heat under 0.55 unless past
// its overheat wait) and Orbit's tree and low-gravity flags; then a catch-up push along the racing line, tilted to the
// ground's slope (uphill or downhill), when over 100 mph, below target speed, steering nearly straight and more than
// rj_plon (orbit.val: 200-400 m) behind player 1 by orbit's measure, taken only for computer trucks while they hold an
// orbit role (the last value stays after the role is dropped; a human's stays 0; orbit is off in Crush, so never
// there). catchupval.cpp plays no part.
void UpdateAiCarControls(AIDriver* d) {
    f32 zero;
    f32 throttle = 1.0f;
    zero = 0.0f;
    f32 brake = 0.0f;
    f32 steer;
    // Steer by angle when the target is more than 1 m ahead, else by the target's sideways offset with no turbo; then
    // split throttle, brake and gear.
    int rev = d->drive.target.speed < zero;
    int targetAhead = rev ? d->drive.target.y < -1.0f : d->drive.target.y > 1.0f;
    if (targetAhead) {
        V2 v;
        v.x = 0.0f;
        v.y = 1.0f;
        f32 lat = SumProd(v.y, d->drive.dir.x, -v.x, d->drive.dir.y);
        if (rev) {
            throttle = LerpRange(0.0f, 0.05f, 1.0f, 0.0f, FAbs(zero));
            steer = (lat + 0.9f * d->body->avel.y) / d->wheel_lock;
            steer = Clamp(steer, -1.0f, 1.0f);
        } else {
            steer = lat / d->wheel_lock;
        }
    } else {
        steer = d->drive.target.x;
        steer = Clamp(steer, -1.0f, 1.0f);
        d->times.f1D4 = d->now.time;
        if (d->now.lateral > 0.0f) {
            d->times.f1E0 = -1000.0f;
        }
        d->flags |= kAiNoTurbo;
    }
    ApplyAiRaceSpeedPolicy(d);
    if (d->pass.speed != 0.0f) {
        d->drive.target.speed = MinF(d->drive.target.speed, d->pass.speed);
    }
    s32 sign = 1;
    CarBody* car = d->body;
    CalculateThrottleBrakeSplit(&throttle, &brake, &sign, d->drive.target.speed,
                                PSVECDotProduct(&car->mtx.rot.z, &car->vel), d->drive.target.lookaheadTime);
    f32 handbrake = 0.0f;
    if (d->mode == kAiModeGrid && GetGreenFlagTime() < d->now.time) {
        brake = 0.0f;
        CarBody* c = d->body;
        f32 speed = PSVECDotProduct(&c->mtx.rot.z, &c->vel);
        handbrake = LerpRange(Mph(3.0f) + d->drive.target.speed, Mph(8.0f) + d->drive.target.speed, 0.0f, 1.0f, speed);
        if (AbsFloat(d->drive.target.speed) <= FLT_EPSILON) {
            brake = 1.0f;
        }
    }
    // Apply yield lifts, flag overrides, pit limits, and feed controls to the car body.
    if (d->talk.liftTimer) {
        if (--d->talk.liftTimer > 10) {
            f32 gap = d->tuning.cur.checks < 2.0f ? Mph(30.0f) : Mph(10.0f);
            if (d->drive.target.speed - d->now.speed < gap) {
                throttle = 0.0f;
            }
        }
    }
    if (d->flags & kAiNoThrottle) {
        throttle = 0.0f;
    }
    if ((d->flags & 0x1150) == 0x1150) {
        steer = 0.0f;
        brake = 1.0f;
    }
    if (d->mode != kAiModeFinished) {
        brake = MaxF(brake, d->hitBrake);
    }
    switch (d->pitStep) {
    case 2:
        brake = 0.5f;
        throttle = 0.0f;
        break;
    case 1:
        if (d->now.speed > Mph(20.0f)) {
            throttle = MinF(throttle, 0.2f);
        }
        break;
    }
    d->hitBrake *= 0.95f * 0.95f;
    f32 clutch = 1.0f;
    if (brake > 0.01f) {
        throttle = 0.0f;
    }
    if (d->body->groundedWheels == 0) {
        steer *= 4.0f;
    }
    ApplySmoothedAiSteering(d, steer);
    SetAiThrottle(d, throttle);
    SetAiBrakeInput(d, brake);
    if (sign == 1) {
        d->body->RequestAiAutoShift();
    } else {
        d->body->RequestGear(sign);
    }
    d->body->SetClutchEngagement(clutch);
    if (sign == -1) {
        CarBody* c = d->body;
        if (c->groundedWheels >= 3 && c->speed < Mph(40.0f)) {
            f32 k = -Lbf(4000.0f) * Clamp(throttle, 0.0f, 1.0f);
            RVec3 f;
            ScaleVector(&f, c->mtx.rot.z, k);
            d->Body()->AddForceAt(f, c->mtx.pos);
        }
    }
    if ((d->flags & 0x140) == 0x140) {
        SetAiSteerDamping(d, 0);
        d->body->SetHandbrake(1.0f);
    } else {
        d->body->SetHandbrake(handbrake);
    }
    int recentlyPlaced = 0;
    if (d->body->def.type == kCarPlayer) {
        f32 own = d->now.time;
        f32 other = d->Body()->placement_time;
        if (own - other < 3.0f) {
            recentlyPlaced = 1;
        }
    }
    if (recentlyPlaced) {
        d->flags |= kAiNoTurbo;
    }
    // Decide turbo and overheat timing, orbit flags, and high-speed downhill push.
    if (!(d->flags & kAiNoTurbo)) {
        if (HasOrbitInfTurbo(d->index)) {
            d->body->engineHeat = 0.0f;
        }
        f32 wait = 4.0f;
        int on = (GetPhysicsRaceOpts()->type & kEventEngineHeat) != 0;
        int late = d->now.time > d->times.overheat && d->body->def.type != kCarPlayer;
        if (on && d->now.time - d->times.turbo > wait) {
            int tap = GetOrbitTurboTap();
            int go =
                IsAboveOrbitThrottle(d->ctl.throttle) &&
                (!tap || d->now.time - d->times.airborne_start > kFrameTime);
            int heat = d->body->engineHeat >= 0.55f;
            if (go) {
                if (!heat || late) {
                    d->flags |= kAiTurboHeld;
                    d->times.turbo = -1000.0f;
                } else if (d->times.turbo < 0.0f) {
                    d->times.turbo = d->now.time;
                }
            }
            int overheating = d->body->overheatTime > 0.0f;
            if (overheating) {
                f32 r = PickAiOverheatTime();
                f32 now = d->now.time;
                d->times.turbo = now;
                d->times.overheat = now + r;
            }
        }
    }
    d->body->SetBoostHeld((d->flags & kAiTurboHeld) != 0);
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
    // Project the ideal line onto the terrain, then scale Y by 1.1 for the extra push
    f32 v = d->now.speed;
    if (v > Mph(100.0f)) {
        f32 over = Clamp(d->drive.target.speed - v, 0.0f, Mph(120.0f) * kFrameTime);
        if (over > 0.0f && FAbs(steer) < 0.05f && IsBehindOrbitRjDistance(d->index)) {
            const ValMatrix& frame = d->Body()->mtx;
            RVec3 n;
            GetHeightfieldHeight(&n, frame.pos.x, frame.pos.z);
            IdealPoint* p = d->lines.cur.il.seg;
            RVec3 dir;
            dir.Set(p->dir.x, 0.0f, p->dir.y);
            RVec3 side;
            PSVECCrossProduct(&n, &dir, &side);
            PSVECCrossProduct(&side, &n, &dir);
            SafeNormalizeVector(&dir);
            dir.y *= 1.1f;
            f32 k = over * d->Body()->mass / kFrameTime;
            ScaleVector(&dir, dir, k);
            d->Body()->AddForceAt(dir, frame.pos);
        }
    }
}

// Unused: no driver joins this list. Destroying a listed driver would replace the first match with the last
// entry and shorten the list by one. A missing driver would leave the list unchanged.
static inline void RemoveFromList(ListedDriver* d) {
    for (int i = 0; i < gAiDriverList.count; i++) {
        if (gAiDriverList.items[i] == d) {
            gAiDriverList.items[i] = gAiDriverList.items[--gAiDriverList.count];
            break;
        }
    }
}

// Unused abstract driver. Destruction would replace its list entry with the last driver.
ListedDriver::~ListedDriver(void) { RemoveFromList(this); }

// Calls ReactToAICarThrown only when the indexed driver is connected.
void AiCarThrown(int car) {
    AIDriver* driver = gAiDrivers[car];
    if (driver->connected) {
        ReactToAICarThrown(driver);
    }
}

// When a throw target enters state five, lets its connected AI driver check whether to spin out.
void OnAiCarThrown(int car) { AiCarThrown(car); }

// AI control contributes no flags. A player car's hybrid controller can still add its own.
u32 AIDriver::Flags(void) { return 0; }

