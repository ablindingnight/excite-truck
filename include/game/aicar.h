#ifndef GAME_AICAR_H
#define GAME_AICAR_H
// Per-car AI driver class (AIDriver, 0x30C bytes), target/proximity structs, and AI update hooks.
// Implemented by aicar.cpp (FindAIObstacleGap lives in aiobst.cpp); used by aidriver, carbody, proxer, and stunts.
#include "game/common.h"
#include "game/idriver.h"
#include "game/idealline.h"
#include "game/aiexc.h"
#include "game/deity.h"
#include "game/carbody.h"
#include "game/proxer.h"

void TransformPoint2DToWorld(V2* out, const V2* in, const ValMatrix* frame);
void UpdateAiDriversHook(void);
void OnAiCarThrown(int car);
int FindAIObstacleGap(CarBody* race_car, V2* steer, u8 side, int flatten);

// The drive targets passed to the control sink.
struct AITarget : V2 {
    // Leaves the target coordinates, speed and lookahead time for the AI to fill in.
    AITarget(void) {}
    // Target speed, m/s: from line, grid or mode; passing eases, avoidance slows, race policy scales, pass.speed caps.
    f32 speed;          // offset 0x8
    // Time horizon for target distance and throttle control. Passing blends it with the predicted time.
    f32 lookaheadTime;  // offset 0xC
};

// A nearby car from a proximity pair: the other car's number, its position and velocity relative to this car, and
// this car's flag of the pair.
struct NearCar {
    // Clears the pair pointer and flag and sets the other car index to -1.
    NearCar(void) {
        pair = 0;
        other = -1;
        flag = 0;
    }
    // Takes relative motion, this car's flag and the other car's ID from the pair, or zeros them when the pair is null.
    NearCar(Pair* p, int car) {
        pair = p;
        if (p) {
            p->GetRelativePos(car, &rel);
            p->GetRelativeVelocity(car, &vel);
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
    // Pair used to compute relative motion. Proximity checks use its close flag and prediction uses its time.
    Pair* pair;  // offset 0x0
    // The other car's position from this one in track space (x across, y ahead): the pair's dpos, turned for this car.
    V2 rel;      // offset 0x4
    // Pair velocity relative to this car. Prediction uses x sideways and y for the gap ahead.
    V2 vel;      // offset 0xC
    // The pair's flag for this car (1 for each scanned car: the scan stops at a 0); copied into avoid hits, never read.
    u8 flag;     // offset 0x14
    // The pair's other car (-1 by default, 0 for a null pair); the avoid, follow and pass targets take it as their car.
    s32 other;   // offset 0x18
};

// The close car found on one side (hit is valid when valid is set); Car() gives its number, or -1. AIDriver::Avoid has
// one per side (filled by ConsiderAvoidTarget); the avoid lane's edge is kept clear of it.
struct SideHit {
    u8 valid;
    // Side clearance projects rel.x half a second ahead using vel.x.
    NearCar hit;
    f32 best;  // now.lateral + rel.x for the selected car. The left keeps the largest and the right the smallest.
    // Counts close candidates tested on this side, even rejected hits. Zero relative X counts on the left.
    s32 count;
    // Returns the other car index for a valid hit, else -1. Both call sites check valid first.
    int Car() const { return valid ? hit.other : -1; }
};

struct SkillEntry;

// AIDriver::mode, copied from DState::mode: 0 races, 1 and 3 below. Reset's 6 is no mode, so the first update sees a
// change; UpdateAiDriverFlag panics on a change to any value but 0, 1 and 3.
enum AiMode {
    kAiModeGrid = 1,     // on the starting grid: ComputeAiGridTarget
    kAiModeFinished = 3  // past the finish: the speed eases off
};
// AIDriver::step: 0 drives; 1 backs a stuck car out (UpdateAiStuckState sets it, UpdateAiStuckRecovery runs it).
enum AiStep { kAiStepStuck = 1 };

// AI controller registered by car index. Tracks line followers, driving targets,
// avoidance and passing state, and steering, throttle and brake inputs.
class AIDriver : public IDriver {
public:
    AIDriver(void);
    void Wake(void);
    void Sleep(void);
    void Pit(void);
    void Wreck(void);
    virtual ~AIDriver(void);
    virtual void Init(CarBody* car, CarDesc* desc);
    virtual u32 Flags(void);
    virtual void Connect(void);
    virtual void Stop(void);
    virtual void Reset(void);
    virtual void OnHit(const RVec3* force, const RVec3* at, int kind, u8* other);
    virtual void OnImpulse(const RVec3* impulse, const RVec3* at, int kind, u8* other);
    virtual void OnPlaced(void);
    // Returns the driver's CarBody. The caller can modify it.
    CarBody* Body(void) const { return body; }
    // The lines blend over 1.5 s when the car changes line.
    struct Followers {
        CenterLine prev;  // The old line still follows the front of the car during the blend.
        CenterLine cur;  // Copy of *deity->Line() used for the new sample during a switch.
        f32 switchTime;  // Physics time of the line change. Reset uses -999 to start outside the blend.
    };
    // The sub-blocks below are the ones Reset clears one by one.
    struct Aim {
        f32 offset;  // Lateral offset at the full lookahead. The second sample updates only speed.
        V2 pos;  // Copy of the first line target before the side offset. The game sets valid but never reads this copy.
        u8 valid;  // Marks the line sample for the lane push. The only GetAiSideOffset call passes steer = 0.
    };
    // AIDriver's drive target, direction and line sample ahead. UpdateAiDriveTarget converts the target to local XZ.
    struct Drive {
        AITarget target;  // After ToAiCarLocalXZ, x is across the car and y is ahead of it.
        u8 pad10[0x10];
        // Local target direction. The divisor is at least 0.01 even for a shorter target vector.
        V2 dir;
        V2 linePos;  // Updated on a valid sample at the greater of one car length and 0.3 s of travel.
        f32 line_speed_ahead;  // Sampled speed, replaced by 40 for segment type 3. No game code reads it back.
        // Set to 0.5 s on awake updates. Only the disabled follow branch uses it to blend toward passLine.
        f32 follow_lookahead_time;
        V2 lineSide;  // Unit vector (dir.y, -dir.x) at the point ahead, used for lane offsets.
        // Normalized direction at a valid sample. The target uses lineSide. No game code reads lineDir.
        V2 lineDir;
        // Line sample at the larger of one car length and 0.3 times speed. Type 3 overrides the sampled speed.
        ILPos ahead;
    };
    // AIDriver's avoidance hits and counts. Each side counts candidates even when its best hit stays unchanged.
    struct Avoid {
        SideHit left;  // Counts rel.x <= 0 even when no hit is kept.
        SideHit right;  // A hit here can set pass.hold to 30, blocking the nudge until it counts down.
        f32 lo;  // Starts at -laneHalf. Clearance from the left car can raise this limit.
        f32 hi;  // Each scan sets hi to laneHalf. Right clearance or negative push can lower it.
        // Last rel.x to improve either side. A matching sign speeds nudge decay while either hit is valid.
        f32 x;
        f32 laneLo;  // Copy of -now.laneHalf at scan start. Side clearance adjusts lo and leaves laneLo alone.
        f32 laneHi;  // Copy of now.laneHalf at scan start. Side clearance adjusts hi and leaves laneHi alone.
        // The other car's rel.y at the last improvement on either side. No game code reads this copy.
        f32 y;
        s32 car;  // Last car to improve either side. A scan with no hits leaves the old number here.
        f32 weight;  // Above 0.05, blends the target toward the point at avoid.line.
        f32 line;  // Current lateral position plus the correction measured half a second ahead. Reused as weight fades.
        f32 push;  // Positive would raise lo and negative would lower hi. All direct stores write zero.
    };
    // AIDriver's follow target stays invalid. The zero follow budget skips CheckFollowTarget.
    struct Tail {
        f32 time;  // Pair time of the follow target. A sooner candidate replaces it.
        f32 weight;  // Blend weight toward the follow line and speed. Stays zero.
        f32 line;  // Offset along lineSide that would steer past the car being followed.
        f32 side;  // The other car's lateral position predicted at pair time (GetPredictedLineX).
        u8 valid;  // never set: CheckFollowTarget never runs (kNearBudget)
        // Follow candidates this scan, so stays 0. More than one would let the follow run with tail.time 4 s or more.
        s32 count;
        // With following disabled, this stays zero. The follow code uses its magnitude to set the gap.
        f32 lateral_heading;
        // Own lateral position projected to pair time.
        f32 predicted_lateral;
        f32 pass_side_offset;  // Disabled follow saves off if car != lastCar or time > 1.1 s. Its sign picks passLine.
        f32 relSpeed;  // Other car's vel.y relative to this car. The disabled follow code adds it to now.speed.
        // Car being followed; stays -1.
        s32 car;
        s32 lastCar;  // Retail reset and the no-target path set -1. The disabled follow path compares it with car.
    };
    // AIDriver's pass target and distances. An equally close candidate can replace a valid target.
    struct Pass {
        u8 valid;  // Cleared for each scan. Once set, only an equal or nearer pass target can replace this one.
        f32 speed;  // A nonzero value caps drive.target.speed after ApplyAiRaceSpeedPolicy.
        f32 dist;  // Current rel.y of the selected pass car. An equal distance lets the later candidate replace it.
        f32 nextDist;  // Signed predicted gap, possibly negative, used to blend speed and lookahead time.
        f32 side;  // Selected rel.x gates both blends and helps set the sign of the nudge increment.
        f32 carSpeed;  // now.speed plus relative vel.y minus 2 mph. Used for the speed blend and nudge.
        // Unless kAiNoPass, stores 0.5 s when calm or 1 s otherwise before testing the candidate.
        f32 prediction_time;
        s32 car;  // Number of the car selected by distance. A change picks a new nudgeDecay.
        s32 lastCar;  // Last valid pass car seen by UpdateAiPass. A change picks a new nudgeDecay.
        // Calls to UpdateAiPass left before another nudge. A right hit can reload 30.
        s32 hold;
        // Lateral bias multiplied by passout before it is added to the side offset.
        f32 nudge;
        // Nudge after decay, saved before UpdateAiPass can add to it. The next decay compares magnitudes.
        f32 lastNudge;
        f32 nudgeDecay;  // Multiplier per scan. Starts at 1 and changes when UpdateAiPass sees a different car.
        f32 nudgeTime;  // The time check passes for a negative value or once now.time is greater.
        // Write-only: UpdateAiPass sets 0; nothing reads it.
        u8 f154;
        u8 pad155[0x164 - 0x155];
    };
    // AIDriver uses the previous now.time for start on entry to mode 0 and finish_time on entry to mode 3.
    struct Times {
        f32 f1D4;  // Records now.time when targetAhead is false and steering uses target.x. No game code reads it back.
        // The lost time kept by UpdateAiLostTime.
        f32 lost;
        // Previous sample time saved on entry to mode 3. The speed factor falls from 1 to 0.7 over 12 s.
        f32 finish_time;
        // Write-only: Reset and UpdateAiCarControls set -1000; nothing reads it.
        f32 f1E0;
        f32 start;  // Previous sample time saved on entry to mode 0 for the startBlend fade from startLane.
        // Write-only: Reset and UpdateAiDriverFlag set -1000; nothing reads it.
        f32 f1E8;
        f32 held;  // First impaired sample, or -1 on a clear sample. The speed change lasts 10 s.
        // Write-only: Reset sets -1000; nothing reads it.
        f32 f1F0;
        // The time of the last impulse from a 'PCAR' body (set in OnImpulse); the steer damping comes on when flag 0x20
        // is set or more than 1 s after it.
        f32 bumped;
        // On finding a gap, take the earlier of now and the old time plus four ticks.
        // Then raise it to at least now - 0.9 s.
        f32 last_obstacle_time;
        f32 turbo;  // Start of the four-second wait. Setting kAiTurboHeld here writes -1000.
        f32 overheat;  // After this time a non-player car can hold turbo even with engineHeat at or above 0.55.
        // Time recorded by UpdateAIDrivingConditions when the last grounded wheel leaves the ground.
        f32 airborne_start;
    };
    // AIDriver's wander settings. GetAiSideOffset blends the interpolated value with orbit wander.
    struct Wander {
        // Wander after the orbit blend, before multiplication by gain.
        f32 cur;
        // Random target from -1 to 1, or -0.5 to 0.5 on the grid. Zero in kEventZone.
        f32 tgt;
        f32 start;  // Wander value at the last pick. OnPlaced and kEventZone set it to zero.
        f32 t0;  // Time the blend toward tgt began. The next pick has a separate time.
        f32 dur;  // Wander blend time in seconds. Zone stores now.time. Other events use 0.9 on the grid and 4 off it.
        f32 next;  // Next pick time. The only caller passes zero, so now.time must exceed it.
        // Returned side offset, including the pass nudge scaled by passout. The sole call skips the lane clamp.
        f32 offset;
    };
    // The AI's steer, throttle and brake outputs (SetAiBrakeInput writes brake, clamped to 0 to 1).
    struct Controls {
        f32 steer;  // Damped steering sent to the body. In the air its magnitude feeds pitch input unless landingSoon.
        // Clamped input sent to the body. The turbo test requires it to exceed the orbit throttle setting.
        f32 throttle;
        // SetAiBrakeInput clamps this to 0 through 1. Direct calls to the car's SetBrake bypass it.
        f32 brake;
    };
    // AIDriver's speed, time and line state. RefreshAiDrivingState updates speed and time even when asleep.
    struct Now {
        f32 time;  // UpdateAiDriverFlag sees the previous sample before this is set to gPhysicsTime.
        f32 speed;  // CarBody speed from the length of vel, including motion across the car.
        f32 laneHalf;  // Half the width left after gAiCarWidth, less 1 ft when calm or 3 ft otherwise.
        f32 lateral;  // Signed ideal-line offset. The side check adds rel.x to compare nearby cars.
        // Ideal line lateral speed. Avoidance projects half a second ahead. The follow projection is disabled.
        f32 latSpeed;
        f32 travel;  // Ideal line travel used to find a tuning exception. An asleep driver keeps the previous sample.
        f32 trackHalf;  // Half the segment width after the 100-fold increase when the previous section lacks bit 0.
        DState* state;  // Pointer from deity->State() at Reset. The driver reads mode and impaired through it.
    };
    // AIDriver's tuning blend. A change of target restarts the blend from the previous target.
    struct Tuning {
        // A change starts from the previous destination, even partway through a blend.
        AITune* from;
        // Reset points to cur. Later, Find selects the tune for now.travel and its onT sets the blend time.
        AITune* to;
        f32 start;  // Time the destination tuning changed. All five blends use the new destination's onT.
        AITune cur;  // The blend updates passout, moveout, pushSens, lookahead and checks.
    };
    // AIDriver's yield, follower and lift state. A connected recipient records the requesting driver's index.
    struct Talk {
        u8 car;  // Requester's index on the car asked to yield. A matching ClearAiTalkCar writes 0xFF.
        u8 f1;  // Yield value kept by the requester on success. If blocked, a nonzero value sets kAiNoThrottle.
        // Cleared on a car hit and on awake line updates. Only the disabled follow path tests it.
        u8 f2;
        // The zero follow budget prevents the increment. FinishAiDriverUpdate still clears this after controls.
        s32 follower_count;
        // Set to 20 on one side car (the left one when turn is 0, else the right); above 10 the AI lifts off near its
        // target speed.
        u8 liftTimer;
    };
    void QueryTransitionTargets(f32 ahead, f32 at,
                                V2* prev_pos, V2* prev_dir, ILPos* prev_il,
                                V2* cur_pos, V2* cur_dir, ILPos* cur_il, f32* speed, V2* pos);
    void TargetLineAhead(f32 ahead, V2* pos, f32* speed, f32* lateral_offset);

    // Staggers lost-time and disabled-state checks by car. They run when the low seven bits are zero.
    s32 tick;              // offset 0x4
    // Written each target update, never read: GetAiSideOffset reads it only with steer set, and its one call passes 0.
    Aim aim;               // offset 0x8
    // Counterclockwise turn test. A 1 selects a negative pit offset and a -2 ft threshold for the passing nudge.
    s32 turn;              // offset 0x18
    // Unread target speed, reset to 10 mph and saved after pit blending but before passing adjustments.
    f32 lineSpeed;         // offset 0x1C
    // Line sample ahead (UpdateAIDrivingConditions) and drive target in car-local XZ (UpdateAiDriveTarget, step 0).
    Drive drive;           // offset 0x20
    // Car avoidance: ScanAiNearbyCars resets sides and limits, ConsiderAvoidTarget fills, ApplyAiSideClearance steers.
    Avoid avoid;           // offset 0x74
    // Follow target: always invalid, as ScanAiNearbyCars' follow budget is 0 and CheckFollowTarget never runs.
    Tail tail;             // offset 0xEC
    // Pass target: SetAiPassTarget keeps the nearest car to pass; UpdateAiPass makes it a side nudge and speed cap.
    Pass pass;             // offset 0x11C
    // The car's ideal-line follower (the deity car's Ideal(), from Init); line place and lookahead come from it.
    IdealFollower* ideal;  // offset 0x164
    // The line followers: cur, and prev for the 1.5 s blend after UpdateAiLinePosition switches lines.
    Followers lines;       // offset 0x168
    // Event times: lost time, start and finish, impairment, bumps, obstacle gaps, turbo and air (Times).
    Times times;           // offset 0x1D4
    // Whether the previous check found no grounded wheels. Only the transition into the air records a new start time.
    u8 wasAirborne;        // offset 0x208
    // Sideways shift to the last obstacle gap. With no gap, a share fading to zero over 0.9 s is still applied.
    f32 obstacle_offset;              // offset 0x20C
    s32 step;              // offset 0x210: an AiStep
    // Step saved on entering kAiStepStuck if this is 2. The default recovery phase restores it and resets this to 2.
    s32 nextStep;          // offset 0x214
    // Stuck step entry time. Phases change at 0.1 and 1 second. Either rear wheel off the ground overrides the phase.
    f32 stepTime;          // offset 0x218
    // Reset clears this value and later sets it to 1.0. No read of the value appears in the game sources.
    f32 f21C;              // offset 0x21C
    // Side-offset wander: PickAiSideOffset picks a random target, GetAiSideOffset blends toward it.
    Wander wander;         // offset 0x220
    // The steer, throttle and brake this update hands the car.
    Controls ctl;          // offset 0x23C
    // Rises by 0.1 below 2 when actual and requested steer signs differ. Clamped to 0 through 1 for reducing steer.
    f32 steerDamp;         // offset 0x248
    // Wheel lock copied from the car body. Divides the steering correction in both forward and reverse.
    f32 wheel_lock;              // offset 0x24C
    // Set when avoidance weight exceeds 0.05, making f254 decay. The zero follow budget leaves tail weight at zero.
    u8 onOffsetLine;       // offset 0x250
    // Starts at 0. Decays by 0.98 squared on the offset line or rises by 0.01 to 1. Only the update reads it.
    f32 f254;              // offset 0x254
    // Reset writes 0.5 here. No driving calculation reads it.
    f32 f258;              // offset 0x258
    // Pit line interpolation weight. Outside grid mode an active pit step adds half the frame time per update.
    f32 pitBlend;          // offset 0x25C
    // Pit step 1 approaches the pit line. Step 2 cuts throttle and applies half brake, then sleeps below 1 mph.
    s32 pitStep;           // offset 0x260
    // Signed offset half a car width past the track edge. Step 1 advances to 2 when lateral error is under two feet.
    f32 pitLine;           // offset 0x264
    s32 mode;              // offset 0x268 (DState::mode): an AiMode
    // This update's sample: speed and time (RefreshAiDrivingState), lane and line position (UpdateAiLineState).
    Now now;               // offset 0x26C
    // The body's src supplies the driver's state, grid target and drive target.
    DeityBlob* deity;      // offset 0x28C
    // Init registers the driver in gAiDrivers at this car index. Reset starts tick at four times the index.
    s32 index;             // offset 0x290
    // Init takes the wheels and deity from this car. The driver sends boost input back to it.
    CarBody* body;         // offset 0x294
    // Borrowed wheel array from the car body. Stuck recovery drops its phase if either rear wheel is off the ground.
    CbWheel* wheels;       // offset 0x298
    // Reset saves this car's skill entry. Skill calculations look it up again. This pointer goes unread.
    SkillEntry* skill;     // offset 0x29C
    // Collision score. Below 15 mph, a score over 100 resets to -200 and triggers stuck or pit handling.
    f32 stuck;             // offset 0x2A0
    // Connect sets this flag for AI updates and nearby-car queries. Init and Stop clear it.
    u8 connected;          // offset 0x2A4
    // On an update frame, sleeping or paused drivers refresh their state and idle with full brake and zero throttle.
    u8 asleep;             // offset 0x2A5
    // The car's impaired flag, copied each update (UpdateAiDisabledState); while set, speed eases to 80% over 10 s.
    u8 held;               // offset 0x2A6
    // Thrown with a player behind, the car queues a spinout for wheel contact even if a random spinout starts at once.
    u8 spinout_pending;               // offset 0x2A7
    // Each passing hit test adds 0.1. Sets a brake floor unless finished, before pit overrides. Decays either way.
    f32 hitBrake;          // offset 0x2A8
    // Init formats the car's driver number here with a leading #. No later code reads the string.
    char name[8];          // offset 0x2AC
    // Reset records the current physics frame here, but no timer uses this copy.
    s32 f2B4;              // offset 0x2B4
    // Grid lane offset applied along the side of the driving line when computing the start target.
    f32 startLane;         // offset 0x2B8
    // Time to blend from the lane offset to the normal target. The weight is the elapsed fraction squared.
    f32 startBlend;        // offset 0x2BC
    // Unread finish marker. Reset clears it. Entering mode 3 records +1 for positive lateral position and -1 otherwise.
    f32 finish_side;              // offset 0x2C0
    // Chase target index. Reset sets -1 and the debug bit needed to pick a rival stays clear.
    s32 rival;             // offset 0x2C4
    // The current racing line's tuning (its blips LineInfo), taken each update; exceptions and target distances use it.
    LineInfo* line;        // offset 0x2C8
    // Peak curvature of the current line (Length(3)). Side offset scales by 1 minus curvature over it, clamped.
    f32 line_length;              // offset 0x2CC
    // AiFlag bits (aiflags.h): cleared by each ComputeAiDriveTarget, then set by the step's rules and the deity.
    u32 flags;             // offset 0x2D0
    // Tuning blend toward the AIExceptions entry for now.travel; Reset starts cur from the line's tune. Knobs: aiexc.h.
    Tuning tuning;         // offset 0x2D4
    // Yield requests between AI cars and the lift timer (Talk).
    Talk talk;             // offset 0x2FC
    u8 pad308[0x30C - 0x308];
};

#endif
