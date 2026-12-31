// Player car: turns a local player's controller into the truck's controls, once a physics tick (59.94 a second).
// The player's SpringCar ("LocalCar (player)") has a HybridDriver holding a PlayerDriver (the human) and an AIDriver
// (every US event gets one). StepCarBodies (carbody.cpp) starts each tick with UpdateControls for each player:
// 1. Record: the live input (PhysDriver) goes into this frame's ReplayPkt and is read back; a replay re-runs from it.
// 2. Choose: the AI drives on the start grid (race controller mode 1, deity.h), after the finish (mode 3), for 0.4 s
//    after each respawn, and while the game mode says the player isn't driving (amaster.cpp); else the player drives.
// 3. Drive: ReadControls sets steering (reversed in mirror mode), throttle, brake, boost ("horn" binding), air pitch
//    (pitchInput, + is nose down), automatic gears and auto reverse (hold the brake when stopped), two pushes with 3+
//    wheels down (at most 15000 N to pull away under 10 mph, 1500 N braking), and rumble (CarBody::push, stallTime).
// 4. Help (A) respawns a stuck truck: 6 s off the road without gaining 107 m, or driving backward (races, Freestyle).
// Input: one Wii Remote a player, held sideways (rjoy.cpp; PhysDriver maps it by controls.cpp's "NES Grip" bindings):
// 2 throttle, 1 brake, +Control Pad boost; steering from KPAD acc.z (none under 0.064 g, full 0.46 g), pitch acc.x/y.
// Unused: air roll, manual gears, reverse button, e-brake, clutch, look, airlift (unbound, or auto_shifting never off);
// start-mode-0 hand-over (Reset clears it); jolt, turn and slip rumble (rjoy.cpp drops it); driver warnings, forced AI,
// DbgFlag (switches stay 0); jump camera (no jump_file); packet playback (state snapshots; flag 0); spotter (empty).
// Talks to: carbody, physdriver, aidriver, deity, physics, amaster, options, csreplay.
#include "game/amaster.h"
#include "game/groundvis.h"
#include "game/physreplay.h"
#include "game/physdriver.h"
#include "game/aidriver.h"
#include "game/assoc.h"

class CarBody;
#include "game/mem.h"
#include "game/common.h"
#include "game/lightset.h"
#include "game/jumpcam.h"
#include "game/playertires.h"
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
#include "game/ball.h"
#include "game/carbody.h"
#include "game/deity.h"
#include "game/idealline.h"
#include "game/statepacket.h"
#include "game/gamemode.h"
#include <string.h>
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include "game/units.h"
#include "game/vecmul.h"
#include <math.h>
#include "game/clamp01.h"
#include "game/springcar.h"
#include "game/eventtype.h"
#include "game/vec3_inl.h"
#include "game/nearzero.h"
#include "game/sndrate.h"
#include "game/spotter.h"

// One recorded replay frame (8 bytes).
struct ReplayPkt {
    // 0..65535 is -3..3; live steering stays in -1..1, + being the steer_right binding (KPAD acc.z < 0).
    u16 steer;
    // throttle and brake: 0..255 is 0..1.
    u8 throttle;
    u8 brake;
    // pitch and roll: 0..255 is -1..1.
    u8 pitch;
    u8 roll;
    union {
        // clutch in the high 4 bits, ebrake in the low 4; 0..15 is 0..1.
        u8 pedals;
        struct {
            u8 clutch : 4;
            u8 ebrake : 4;
        } input;
    };
    // The gear plus 1.
    u8 gear : 3;
    u8 reverse : 1;
    u8 help : 1;
    u8 airlift : 1;
    u8 horn : 1;
    u8 throttle_just_pressed : 1;
};

// The race-start lead time (seconds), read by racing (RacingOverlay::ChooseCamera). It is the first object of this
// file.
extern const f32 kRaceStartLeadTime = 3.0f;

f32 lbl_8055A468 = 7.5f;  // written, never read
f32 lbl_8055A46C = 12.5f;  // written, never read

// A raw pad value mapped from [inLo, inHi] onto [outLo, outHi], clamped.
static inline f32 PadRange(u32 v, f32 inLo, f32 inHi, f32 outLo, f32 outHi) {
    return LerpRange(inLo, inHi, outLo, outHi, (f32)v);
}
// Writes the first three components of a plus k times the corresponding components of d to the output vector.
template <class O> static inline void PcAddScaled(O* o, const f32* a, const f32* d, f32 k) {
    o->x = a[0] + d[0] * k;
    o->y = a[1] + d[1] * k;
    o->z = a[2] + d[2] * k;
}


class IDriver;
class HybridDriver;
class PlayerDriver;
class RecorderIface;
struct Recorder;

void InitPlayerTires(HybridDriver* driver);




HybridDriver* gHybridDrivers[kLocalPlayerSlots];
ReplayPkt* gReplayPacketBuffers[kLocalPlayerSlots];

s32 gHybridDriverCount;
f32 lbl_8055E51C;  // written, never read
u8 gDriverWarningShown;
u8 gHideHybridRider;  // debug switch: never set to anything but 0
u8 gCheckCarProgress;
u8 gShowDriverWarnings;  // debug switch: never set to anything but 0
s32 gRecordedFrameCount;
u8 gForceAiDriver;
u8 gForcePlayerDriver;  // debug switch: never set to anything but 0
u8 gDisableLowSpeedSteeringAssist;  // debug switch: never set to anything but 0
u8 gAirliftEnabled;  // debug switch: never set to anything but 0
u8 gAirliftHeld;


// What the replay Recorder is built on: the slots of physdriver.h's DriverInterface, in the same order and with the
// same types, every one pure, destructor last (0x80). It has no constructor and no defaults of its own.
class RecorderIface {
public:
    virtual void SetMaxGear(int gear) = 0;
    virtual f32 Steer(f32 speed) = 0;
    virtual f32 Throttle(void) = 0;
    virtual f32 Brake(void) = 0;
    virtual f32 ClutchEngagement(void) = 0;
    virtual f32 EBrake(void) = 0;
    virtual s32 Gear(void) = 0;
    virtual void SetGear(s32 v) = 0;
    virtual void SetThrottle(f32 t) = 0;
    virtual int Horn(void) = 0;
    virtual int ThrottleJustPressed(void) = 0;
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
    virtual int IsDigitalSteer(void) = 0;
    virtual int IsDigitalBrake(void) = 0;
    virtual int IsDigitalThrottle(void) = 0;
    virtual u8 IsWiiRemote(void) = 0;
    virtual s32 DrivingOptionSection(void) = 0;
    virtual s32 OptionSection(void) = 0;
    virtual void Buttons(void) = 0;
    virtual void SetRumble(u8 a) = 0;
    virtual void PushTiltHistory(void) = 0;
    virtual ~RecorderIface(void) = 0;
};

// Provides empty base cleanup when a hybrid driver deletes its input recorder.
inline RecorderIface::~RecorderIface(void) {}

#include "game/idriver_inl.h"

class FieldSaver;

/* Its allocation tag is "Hybrid". */
// The local player's controller: forwards to the ai and player drivers (active is the one in use).
class HybridDriver : public IDriver {
public:
    HybridDriver(IDriver* ai_driver, PlayerDriver* player_driver);
    virtual ~HybridDriver(void);
    virtual void Init(CarBody* car, CarDesc* desc);
    virtual void SetCar(CarBody* car);
    virtual u32 Flags(void);
    virtual int GetPacketSize(const u8* packet);
    virtual void ApplyPackets(const u8* a, const u8* b, f32 t, int* size_a, int* size_b);
    virtual int FillPacket(u8* packet);
    virtual void Connect(void);
    virtual void Stop(void);
    virtual void Update(void);
    virtual void Reset(void);
    virtual void PostRace(void);
    virtual void OnHit(const RVec3* force, const RVec3* at, int kind, u8* other);
    virtual void OnImpulse(const RVec3* impulse, const RVec3* at, int kind, u8* other);
    virtual void Lap(void);
    virtual void OnPlaced(void);
    virtual void UpdateControls(void);
    void SwitchActive(IDriver* next);
    IDriver* GetPlayerDriver(void);
    Recorder* rec;          // offset 0x4
    IDriver* ai;            // offset 0x8 (whoever drives when the player does not)
    PlayerDriver* player;   // offset 0xC
    IDriver* active;        // offset 0x10
    DeityBlob* deity;       // offset 0x14
    IdealFollower* ideal;   // offset 0x18
    s32 index;              // offset 0x1C
    CarBody* body;          // offset 0x20
    // Help was down at the last update, so only a new press counts.
    u8 help_held;                 // offset 0x24
    // Start mode 0's player start, never used: Connect's Reset clears this right after Init, before any update.
    bool manualStart;       // offset 0x25
    // Always 1 once Connect's Reset has run, so the hand-over on an ideal line segment of type 0 never happens.
    bool handedToAi;        // offset 0x26
    // def.flags & 3, picks the player's tire records; 0x10000 until Init.
    s32 playerIndex;        // offset 0x28
    // The last time the car made progress; 6 s without it lets Help respawn the car.
    f32 progress_time;                // offset 0x2C
    // Ideal line travel at the last progress mark.
    f32 progress_distance;                // offset 0x30
    // Reset writes 0 and then 1 to this flag.
    volatile bool can_progress;      // offset 0x34
    u8 pad35[3];
    u8 reset_tires_on_connect;                 // offset 0x38
};

// The player's own driver (allocation tag "PlayerDriver").
class PlayerDriver : public IDriver {
public:
    PlayerDriver(void);
    virtual ~PlayerDriver(void);
    virtual u32 Flags(void);
    virtual void Init(CarBody* car, CarDesc* desc);
    virtual void SetCar(CarBody* car);
    virtual void Connect(void);
    virtual void Stop(void);
    virtual void Update(void);
    virtual void Reset(void);
    virtual void OnHit(const RVec3* force, const RVec3* at, int kind, u8* other);
    virtual void OnImpulse(const RVec3* impulse, const RVec3* at, int kind, u8* other);
    virtual void OnPlaced(void);
    virtual void ReadControls(void);
    virtual void SaveOptions(FieldSaver* saver);
    virtual void vf50(void);
    void UpdateAutoReverse(void);
    // Hold the car still: full brake, no throttle, no steering.
    void LockControls(void) {
        body->SetBrake(1.0f);
        body->SetThrottle(0.0f);
        body->SetSteering(0.0f);
    }
    bool autoShift;    // offset 0x4
    // "auto_clutch" option, forced on with autoShift; only saved back, nothing else reads it.
    bool autoClutch;   // offset 0x5
    // Set by Connect and reset to -1 by Stop; never read.
    s32 padIndex;      // offset 0x8
    s32 last_hit_frame;           // offset 0xC: the frame of the last OnHit
    // Impulses on the car since the last ReadControls, for the jolt rumble (which reaches no motor: see top).
    RVec3 jolt;        // offset 0x10
    f32 joltScale;     // offset 0x1C ("ff_jolt")
    // The last 4 frames' jolt, indexed by gPhysicsFrame % 4.
    f32 joltHist[4];   // offset 0x20
    s32 auto_reverse_state; // offset 0x30: 0 without automatic shifting, 3 reversing, 4 driving, 5 and up about to reverse
    CarBody* body;     // offset 0x34
    Recorder* input;         // offset 0x38
    s32 index;         // offset 0x3C
    // Smoothed rumble from rough ground.
    f32 roughness_rumble;           // offset 0x40
};



// Builds the local player's car: driver, hybrid controller and the car itself.
CollVolume* BuildLocalPlayerCar(void) {
    PlayerDriver* drv;
    HybridDriver* hyb;
    RaceOpts* prof = GetPhysicsRaceOpts();
    IDriver* ctl = GetGameMode()->CreateDriver();
    gCheckCarProgress = (prof->type >> 8) & 1;
    if (prof->type == kEventCrush) {
        gCheckCarProgress = 0;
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
    drv = new ("PlayerDriver") PlayerDriver;
    hyb = new ("Hybrid") HybridDriver(ctl, drv);
    return new ("LocalCar (player)") SpringCar(hyb);
}

// The first HybridDriver allocates an array of 36000 replay packets for each league player.
void AllocateReplayBuffers(void) {
    s32 n = LeagueGetPlayerCount();
    for (int i = 0; i < n; i++) {
        gReplayPacketBuffers[i] = new ("replaypkt") ReplayPkt[36000];
    }
    DebugPrint("playcar: allocating %dK for replay", n * 36000 * sizeof(ReplayPkt) / 1024);
}

// The last HybridDriver deletes the packet arrays for the current league player count and clears their pointers.
void FreeReplayPktBuffers(void) {
    s32 n = LeagueGetPlayerCount();
    for (int i = 0; i < n; i++) {
        delete[] gReplayPacketBuffers[i];
        gReplayPacketBuffers[i] = 0;
    }
}

// Reports playback finished when the next frame reaches the recorded count or the arena finish delay has elapsed.
int IsPlaybackFinished(void) {
    return gPhysicsFrame + 1 >= gRecordedFrameCount || HasArenaFinishDelayElapsed();
}

// Nothing calls this.
static f32 TickCountAsFloat(s32 ticks) { return (f32)ticks; }

// Registers the driver in gHybridDrivers (allocating the replay buffers for the first), clears the driver warning
// flags, keeps ai_driver and player_driver with none active and no recorder yet, and starts the spotter if needed.
HybridDriver::HybridDriver(IDriver* ai_driver, PlayerDriver* player_driver) {
    if (gHybridDriverCount == 0) {
        AllocateReplayBuffers();
    }
    gHybridDrivers[gHybridDriverCount++] = this;
    reset_tires_on_connect = 1;
    gDriverWarningShown = 0;
    gShowDriverWarnings = 0;
    ai = ai_driver;
    player = player_driver;
    active = 0;
    rec = 0;
    playerIndex = 0x10000;
    if (!IsSpotterStarted()) {
        SpotterBegin();
    }
    f32 t = 0.001f * (f32)fn_801293A4();
    f32 v = t - 5.0f;
    lbl_8055A46C = t;
    lbl_8055A468 = MaxF(0.5f, v);
}


extern u8 gForceAiDriver;

// The car's replay recorder (0x24): writes packets into the car's replay buffer.
struct Recorder : public RecorderIface {
    DriverInterface* src;
    // The current frame's packet, at start + gPhysicsFrame.
    ReplayPkt* buf;
    // Frames recorded; a playing replay pauses at the last one.
    s32 pos;
    // Never accessed.
    u8 pad10;
    // [0] digital steer, [1] digital throttle, [2] digital brake, [3] Wii Remote; set only when recording.
    u8 cfg[4];
    u8 pad15[3];
    // Packet 0 of the car's replay buffer.
    ReplayPkt* start;
    // 36000 packets, one a physics frame (10 minutes); later frames reuse the last one.
    s32 cap;
    // The number it was made with: picks its buffer and PhysDriver.
    s32 id;

    ReplayPkt* GetPacket(void);

    virtual void SetMaxGear(int gear);
    virtual f32 Steer(f32 speed);
    virtual f32 Throttle(void);
    virtual f32 Brake(void);
    virtual f32 ClutchEngagement(void);
    virtual f32 EBrake(void);
    virtual s32 Gear(void);
    virtual void SetGear(s32 gear);
    virtual void SetThrottle(f32 throttle);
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
    virtual void SetRumbleB(f32 strength, f32 turn, f32 coefficient);
    virtual void SetRumbleC(f32 a, f32 b);
    virtual int IsDigitalSteer(void);
    virtual int IsDigitalBrake(void);
    virtual int IsDigitalThrottle(void);
    virtual u8 IsWiiRemote(void);
    virtual s32 DrivingOptionSection(void);
    virtual s32 OptionSection(void);
    virtual void Buttons(void);
    virtual void SetRumble(u8 a);
    virtual void PushTiltHistory(void);

    // HybridDriver::Init starts the player's replay buffer at packet zero.
    // It saves the driver's control settings only when recording.
    Recorder(s32 n) {
        id = n;
        LeagueGetPlayerCount();
        cap = 36000;
        buf = start = gReplayPacketBuffers[n];
        src = GetOrCreatePhysDriver(n);
        pos = 0;
        gRecordedFrameCount = 0;
        if (IsReplayRecording()) {
            cfg[0] = src->IsDigitalSteer();
            cfg[1] = src->IsDigitalThrottle();
            cfg[2] = src->IsDigitalBrake();
            cfg[3] = src->IsWiiRemote();
        }
    }
};


// Ends the spotter if it was started, deletes and clears rec, ai and player, and frees the replay packet buffers when
// the last HybridDriver is gone (gHybridDriverCount reaches 0).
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


// Takes playerIndex from the low 2 bits of the car's flags, makes the "repl_di" Recorder as the player driver's input,
// sets manualStart or handedToAi from start.mode, inits ai and player, and sets gForceAiDriver under OptProfile().
void HybridDriver::Init(CarBody* car, CarDesc* desc) {
    playerIndex = car->def.flags & 3;
    Recorder* recorder = new ("repl_di") Recorder(playerIndex);
    rec = recorder;
    player->input = recorder;
    manualStart = desc->start.mode == 0;
    handedToAi = desc->start.mode != 0;
    body = car;
    index = car->index;
    deity = GetDeityCarByIndex(index);
    ideal = deity->Ideal();
    ai->Init(car, desc);
    player->Init(car, desc);
    if (OptProfile()) {
        gForceAiDriver = 1;
    }
}

// Stores the car and its index, then calls SetCar on the AI driver followed by the player driver.
void HybridDriver::SetCar(CarBody* car) {
    body = car;
    index = car->index;
    ai->SetCar(car);
    player->SetCar(car);
}

// Returns 0 in packet playback. Otherwise sets the recorder's rumble to 0 if physics is paused and returns 4 with no
// active driver, else active->Flags() plus 0x10 if can_progress is clear and 0x100 if gHideHybridRider is set.
u32 HybridDriver::Flags(void) {
    if (!IsPhysicsPacketPlayback()) {
        if (rec && IsPhysicsPaused()) {
            rec->SetRumble(0);
        }
        if (active) {
            u32 f = active->Flags();
            if (!can_progress) {
                f |= 0x10;
            }
            if (gHideHybridRider) {
                f |= 0x100;
            }
            return f;
        }
        return 4;
    }
    return 0;
}

// Forwards the rumble switch to the live driver, which stops an assigned channel when switched off.
void Recorder::SetRumble(u8 a) {
    src->SetRumble(a); }

// Clears the active driver, gives the spotter the car, and switches to ai and then to the player driver; the first time
// (reset_tires_on_connect) it calls ResetPlayerTires(playerIndex). Ends with Reset().
void HybridDriver::Connect(void) {
    SwitchActive(0);
    SpotterSetCar(body);
    IDriver* cur = GetPlayerDriver();
    if (cur != ai) {
        SwitchActive(ai);
    } else {
        SwitchActive(player);
    }
    SwitchActive(cur);
    if (reset_tires_on_connect) {
        reset_tires_on_connect = 0;
        ResetPlayerTires(playerIndex);
    }
    Reset();
}

// Stops the active child driver if present and leaves the hybrid with no active driver.
void HybridDriver::Stop(void) {
    SwitchActive(0); }

// Ground surface types 0 and 1 count as road: they suppress the off-road driver warning.
enum RoadSurface { kRoadSurface0, kRoadSurface1 };

// Unused road warning test. Accepts surface 0 or 1. The driver warning switch stays off.
int is_road_surface(int surface) {
    return surface == kRoadSurface1 || surface == kRoadSurface0;
}

// Gives the recording helpers a writable reference to the selected control packet.
static inline ReplayPkt& CurPkt(Recorder* recorder) { return *recorder->GetPacket(); }
// Stores the 16-bit steering sample for this frame, with -3 and 3 at the ends of the range.
static inline void SetSteer(Recorder* recorder, int steer) { CurPkt(recorder).steer = steer; }
// Writes the throttle amount as a byte, separate from the flag for a new throttle press.
static inline void SetThrottle(Recorder* recorder, int throttle_input) { CurPkt(recorder).throttle = throttle_input; }
// Stores the regular brake amount as a byte in the selected control packet.
static inline void SetBrake(Recorder* recorder, int brake) { CurPkt(recorder).brake = brake; }
// Writes clutch engagement to the high four bits of the shared pedal byte.
static inline void SetClutch(Recorder* recorder, int clutch) { CurPkt(recorder).input.clutch = clutch; }
// Stores the handbrake in the low four pedal bits. The default binding leaves them zero.
static inline void SetEBrake(Recorder* recorder, int ebrake) { CurPkt(recorder).input.ebrake = ebrake; }
// Stores the gear plus one in three bits so reverse gear fits as zero.
static inline void SetGear(Recorder* recorder, u8 gear) { CurPkt(recorder).gear = gear; }
// Records the reverse control separately from the encoded gear and automatic reverse state.
static inline void SetReverse(Recorder* recorder, u8 reverse) { CurPkt(recorder).reverse = reverse; }
// Saves whether help is held so the driver can detect the start of a press.
static inline void SetHelp(Recorder* recorder, u8 help) { CurPkt(recorder).help = help; }
// Stores the airlift bit. Its default binding is empty and the respawn check stays disabled.
static inline void SetAirlift(Recorder* recorder, u8 airlift) { CurPkt(recorder).airlift = airlift; }
// Records the horn button used for boost. The driver clears it when GetFramesSincePause() is below 40.
static inline void SetHorn(Recorder* recorder, u8 horn) { CurPkt(recorder).horn = horn; }
// Stores the throttle press flag in the current replay packet's one-bit field.
static inline void SetThrottleJustPressed(Recorder* recorder, u8 throttle_just_pressed) {
    CurPkt(recorder).throttle_just_pressed = throttle_just_pressed;
}
// Stores pitch from -1 through 1 as a byte in the control packet.
static inline void SetPitch(Recorder* recorder, int pitch) { CurPkt(recorder).pitch = pitch; }
// Stores roll before the direction multiplier. With both roll bindings empty, zero encodes as 128.
static inline void SetRoll(Recorder* recorder, int roll) { CurPkt(recorder).roll = roll; }

extern u8 gForcePlayerDriver;

int QuantizeTo16Bits(f32 x, f32 lo, f32 hi);
int ConvertRangeToByte(f32 x, f32 lo, f32 hi);
int QuantizeTo4Bits(f32 x, f32 lo, f32 hi);


// Each tick: points the recorder at this frame's packet (storing the inputs in it while recording; pausing physics at
// the end of playback), switches to the AI or player driver and reads the player's controls, and tracks can_progress,
// respawning a stuck truck on a new Help press. The "Don't leave the road!" warning never shows (see top).
void HybridDriver::UpdateControls(void) {
    DState* info = deity->State();
    f32 now = gPhysicsTime;
    Recorder* rec = this->rec;
    f32 speed = body->Speed();
    s32 frame = gPhysicsFrame;
    if (frame >= rec->cap) {
        frame = rec->cap - 1;
    }
    rec->buf = rec->start + frame;
    // Recording is on in every live race (off only during a replay): pack the inputs; a replay pauses at its end.
    if (IsReplayRecording()) {
        if (frame >= rec->pos) {
            gRecordedFrameCount = rec->pos = frame + 1;
        }
        SetSteer(rec, QuantizeTo16Bits(rec->src->Steer(speed), -3.0f, 3.0f));
        SetBrake(rec, ConvertRangeToByte(rec->src->Brake(), 0.0f, 1.0f));
        SetThrottle(rec, ConvertRangeToByte(rec->src->Throttle(), 0.0f, 1.0f));
        SetClutch(rec, QuantizeTo4Bits(rec->src->ClutchEngagement(), 0.0f, 1.0f));
        SetEBrake(rec, QuantizeTo4Bits(rec->src->EBrake(), 0.0f, 1.0f));
        SetGear(rec, rec->src->Gear() + 1);
        SetReverse(rec, rec->src->Reverse());
        SetHelp(rec, rec->src->Help());
        SetAirlift(rec, rec->src->Airlift());
        SetHorn(rec, rec->src->Horn());
        SetThrottleJustPressed(rec, rec->src->ThrottleJustPressed());
        SetPitch(rec, ConvertRangeToByte(rec->src->Pitch(), -1.0f, 1.0f));
        SetRoll(rec, ConvertRangeToByte(rec->src->Roll(), -1.0f, 1.0f));
    }
    if (IsReplayPlaying() && frame >= rec->pos - 1) {
        PausePhysics();
        SetPhysicsFrame(gPhysicsFrame);
    }
    this->rec->Buttons();
    if (body->groundedWheels) {
        this->rec->PushTiltHistory();
    }
    // Who drives (late = just respawned; gForceAiDriver, OptPaTest, jump camera, manualStart never apply: see top).
    if (!gForcePlayerDriver) {
        bool late = gPhysicsTime - body->placement_time < 0.4f;
        if (info->mode == 3 || gForceAiDriver || OptPaTest() || late) {
            SwitchActive(ai);
        } else if (manualStart) {
            if (!handedToAi) {
                SwitchActive(player);
            } else {
                SwitchActive(ai);
            }
        } else if (info->mode == 1) {
            SwitchActive(ai);
        } else if (!IsPlayerDrivingCar(index) || IsJumpCamActive(index)) {
            SwitchActive(ai);
        } else {
            SwitchActive(player);
        }
    } else {
        SwitchActive(player);
    }
    if (active == player) {
        player->ReadControls();
    } else {
        this->rec->SetRumble(0);
    }
    int helpPressed = 0;
    if (this->rec->Help()) {
        if (!help_held) {
            helpPressed = 1;
        }
        help_held = 1;
    } else {
        help_held = 0;
    }
    // Stuck test: a mode's CheckCarStuck (Freestyle, only when a teleport fires), else no damage, 5 s since the last
    // respawn, then backward driving or 6 s off the road; only with gCheckCarProgress (event bit 0x100, not Crush).
    u8 stuck = 0;
    if (GetGameMode()->CheckCarStuck(index, &stuck)) {
        if ((can_progress = !stuck)) {
            progress_time = MaxF(progress_time, now);
        }
    } else {
        f32 dist = body->src->Ideal()->travel;
        f32 moved = dist - progress_distance;
        int canBeStuck;
        int wrongWay = (body->src->State()->flags >> 2) & 1;
        canBeStuck = NearZero(body->damage);
        if (canBeStuck) {
            canBeStuck = now - body->placement_time >= 5.0f;
        }
        if (wrongWay && canBeStuck) {
            can_progress = 0;
        } else if (moved > 6.0f * Mph(40.0f) || moved < -500.0f || !canBeStuck || !IsPositionOffRoad(&body->mtx.pos)) {
            progress_distance = dist;
            progress_time = MaxF(progress_time, now);
            can_progress = 1;
        } else if (now - progress_time > 6.0f) {
            can_progress = 0;
            progress_time = now - 6.0f + 1.0f;
            progress_distance = dist - 6.0f * Mph(40.0f) + Mph(40.0f);
        }
    }
    // An open challenge list or disabled progress check suppresses the Help respawn
    if (IsChalListOpen() || !gCheckCarProgress) {
        progress_time = now;
        can_progress = 1;
    }
    if (!can_progress && helpPressed) {
        can_progress = 1;
        progress_time = MaxF(progress_time, now);
        RespawnArenaCar(index);
    }
    if (!handedToAi) {
        IdealPoint* seg = ideal->il.seg;
        if ((seg ? seg->type : 3) == 0) {
            handedToAi = 1;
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
            PhobPrintPlayer(playerIndex, "\x01" "Don't leave the road!");
        }
    }
}

// Unused: reverse and alt_reverse are never bound, so this stays false. Auto reverse can still request gear -1.
int Recorder::Reverse(void) {
    return buf->reverse != 0; }

// Maps the current packet's throttle byte from 0 through 255 to a value from 0 to 1.
f32 Recorder::Throttle(void) {
    return PadRange(buf->throttle, 0.0f, 255.0f, 0.0f, 1.0f);
}

// Maps the current packet's brake byte from 0 through 255 to a value from 0 to 1.
f32 Recorder::Brake(void) {
    return PadRange(buf->brake, 0.0f, 255.0f, 0.0f, 1.0f);
}

// Reads the recorded help button. A new press can respawn the car only when it cannot make progress.
int Recorder::Help(void) {
    return buf->help != 0; }

// Asks the live driver to save tilt history on grounded frames, subject to the channel and camera checks.
void Recorder::PushTiltHistory(void) {
    src->PushTiltHistory(); }

// Polls the live driver's display and D-pad buttons for player events independently of the recorded controls.
void Recorder::Buttons(void) {
    src->Buttons(); }

// Clamps a pedal sample to its range, rounds it to a byte and keeps the upper four bits.
int QuantizeTo4Bits(f32 x, f32 lo, f32 hi) { return ((int)(0.5f + LerpRange(lo, hi, 0.0f, 255.0f, x)) >> 4) & 0xF; }

// Maps brake, throttle, pitch and roll from their input ranges to the nearest integer from 0 through 255.
int ConvertRangeToByte(f32 x, f32 lo, f32 hi) { return (int)(0.5f + LerpRange(lo, hi, 0.0f, 255.0f, x)); }

// Clamps steering to the supplied range and rounds it to a value from 0 through 65535.
int QuantizeTo16Bits(f32 x, f32 lo, f32 hi) { return (int)(0.5f + LerpRange(lo, hi, 0.0f, 65535.0f, x)); }

// Returns the current packet without advancing. Recording caps the frame index at 35999.
ReplayPkt* Recorder::GetPacket(void) { return buf; }

// Calls UpdateControls on each hybrid driver in registration order.
void UpdateHybridDriverControls(void) {
    HybridDriver** driver_slot = gHybridDrivers;
    for (int i = 0; i < gHybridDriverCount; i++) {
        (*driver_slot)->UpdateControls();
        driver_slot++;
    }
}

// Updates controls for every hybrid driver before the car step checks whether to run the AI hook.
void UpdatePlayerCarControls(void) { UpdateHybridDriverControls(); }

// Updates the active driver if present, then calls the empty SpotterUpdate hook either way.
void HybridDriver::Update(void) {
    IDriver* o = active;
    if (o) {
        o->Update();
    }
    SpotterUpdate();
}

// Resets the controller: help_held set, manualStart off and handedToAi on, gDriverWarningShown cleared, the recorder
// rewound (its recorded length too while recording a replay), both drivers reset and the player driver connected as
// the active one; resets the spotter and the progress tracking (can_progress on, progress_time 10).
void HybridDriver::Reset(void) {
    this->help_held = 1;
    this->manualStart = 0;
    this->handedToAi = !this->manualStart;
    gDriverWarningShown = 0;
    Recorder* recorder = rec;
    if (IsReplayRecording()) {
        recorder->pos = 0;
        gRecordedFrameCount = 0;
    }
    recorder->buf = recorder->start;
    ai->Reset();
    player->Reset();
    SwitchActive(0);
    SwitchActive(GetPlayerDriver());
    SpotterReset();
    can_progress = 0;
    progress_distance = 0.0f;
    can_progress = 1;
    progress_time = 10.0f;
}

// Resets the player's four tire records for the current vehicle after the race.
void HybridDriver::PostRace(void) {
    InitPlayerTires(this); }

// Forwards hits to the active driver, including the zero vectors and kind 0x3EA sent by SpringCar::HitWall.
void HybridDriver::OnHit(const RVec3* force, const RVec3* at, int kind, u8* other) {
    active->OnHit(force, at, kind, other); }

// Returns if there is no active driver. For the player, if warnings are enabled, none is marked shown
// and kind differs from 1, marks the warning shown and calls the empty PhobPrintPlayer. Then forwards
// the impulse to the active driver.
void HybridDriver::OnImpulse(const RVec3* impulse, const RVec3* at, int kind, u8* other) {
    if (!active) {
        return;
    }
    if (active == player && gShowDriverWarnings && !gDriverWarningShown && kind != 1) {
        gDriverWarningShown = 1;
        PhobPrintPlayer(playerIndex, "Hit object!");
    }
    active->OnImpulse(impulse, at, kind, other);
}

// Calls the empty spotter lap hook when the car crosses a lap boundary.
void HybridDriver::Lap(void) {
    SpotterOnLap(this); }

// Forwards OnPlaced to the active driver if one is set.
void HybridDriver::OnPlaced(void) {
    IDriver* o = active;
    if (o) {
        o->OnPlaced();
    }
}

// Makes `next` the active driver (offset 0x10): the old one stops, the new one connects.
void HybridDriver::SwitchActive(IDriver* next) {
    IDriver* cur = active;
    if (next != cur) {
        if (cur) {
            cur->Stop();
        }
        active = next;
        if (next) {
            next->Connect();
        }
    }
}

// Returns the hybrid's player driver even when the AI is currently driving.
IDriver* HybridDriver::GetPlayerDriver(void) { return player; }

// Unused packet size query. Player and AI both inherit the zero-byte default, so their sum is zero.
int HybridDriver::GetPacketSize(const u8* packet) {
    int size = player->GetPacketSize(packet);
    return size + ai->GetPacketSize(packet + size);
}

// Unused: packet playback stays off (see top). Applies the player driver's packet, then the ai driver's packet after
// it; *size_a and *size_b are the two drivers' sizes added up. Then calls SpotterOnApplyPackets and clears look_back.
void HybridDriver::ApplyPackets(const u8* a, const u8* b, f32 t, int* size_a, int* size_b) {
    int ax;
    int ay;
    int bx;
    int by;
    player->ApplyPackets(a, b, t, &ax, &ay);
    ai->ApplyPackets(a + ax, b + ay, t, &bx, &by);
    *size_a = ax + bx;
    *size_b = ay + by;
    SpotterOnApplyPackets();
    body->look_back = 0;
}

// Unused packet writer. The player and AI would both return zero bytes through IDriver.
int HybridDriver::FillPacket(u8* packet) {
    u8* p = packet + player->FillPacket(packet);
    p += ai->FillPacket(p);
    return p - packet;
}

// Starts with no car body or input and a pad index of -1.
PlayerDriver::PlayerDriver(void) {
    body = 0;
    input = 0;
    padIndex = -1;
}



// When the player driver becomes active (and from Init): sets remote_air_control from IsWiiRemote, syncs
// "auto_shifting" and "auto_clutch" (always on: no writer of false; auto shifting forces autoClutch on and sets
// auto_reverse_state 4, else 0) and three more options it drops, gives the input the gear and drive_throttle, takes
// its id, clears the jolt.
void PlayerDriver::Connect(void) {
    body->remote_air_control = input->IsWiiRemote();
    body->steerYawDamping = 0;
    body->air_gravity_blend = 1.0f;
    bool shift = true;
    autoShift = shift;
    SyncOptionBool(input->DrivingOptionSection(), "auto_shifting", &autoShift);
    autoClutch = true;
    SyncOptionBool(input->DrivingOptionSection(), "auto_clutch", &autoClutch);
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
    SyncOptionBool(input->DrivingOptionSection(), "arc_stability_help", &stability);
    SyncOptionBool(input->DrivingOptionSection(), "arcade_braking_help", &braking);
    SyncOptionBool(input->DrivingOptionSection(), "hardcore_mode", &hardcore);
    if (DbgFlag(4)) {
        hardcore = true;
    }
    if (hardcore) {
        stability = false;
        braking = false;
    }
    input->SetGear(body->GetGear());
    input->SetThrottle(body->drive_throttle);
    padIndex = input->id;
    jolt.x = 0.0f;
    jolt.y = 0.0f;
    jolt.z = 0.0f;
    memset(joltHist, 0, sizeof(joltHist));
}

// Passes the car throttle to the live driver on connection. The driver clamps it to the range 0 to 1.
void Recorder::SetThrottle(f32 throttle) {
    src->SetThrottle(throttle); }

// Forwards the original gear and stores (gear + 1) in the packet's three-bit field.
void Recorder::SetGear(s32 gear) {
    src->SetGear(gear);
    buf->gear = gear + 1;
}

// Returns the driving options section shared by the player's shift, clutch and driving assist settings.
s32 Recorder::DrivingOptionSection(void) {
    return src->DrivingOptionSection(); }

// The saved IsWiiRemote answer (PhysDriver::Init always gives 1), saved only while recording; replays reuse it.
u8 Recorder::IsWiiRemote(void) {
    return cfg[3]; }

// SwitchActive clears the boost input and rumble when leaving this driver.
void PlayerDriver::Stop(void) {
    body->remote_air_control = 0;
    body->SetBoostHeld(0);
    body->throttle_just_pressed = 0;
    input->SetRumble(0);
    body->look_back = 0;
    padIndex = -1;
}

// Stores the car and its index, calls Connect, zeroes jolt and joltHist, and sets joltScale to 1.0f unless input's
// "ff_jolt" option already has a value, which is then used (otherwise the option is created from 1.0f).
void PlayerDriver::Init(CarBody* car, CarDesc* desc) {
    body = car;
    index = car->index;
    Connect();
    jolt.x = 0.0f;
    jolt.y = 0.0f;
    jolt.z = 0.0f;
    memset(joltHist, 0, sizeof(joltHist));
    joltScale = 1.0f;
    GetOrSetOptionFloat(input->OptionSection(), "ff_jolt", &joltScale);
}

// Returns the controller channel's options section for loading the force-feedback jolt scale.
s32 Recorder::OptionSection(void) {
    return src->OptionSection(); }

// Stores the car body pointer and copies the car's index into the player driver.
void PlayerDriver::SetCar(CarBody* car) {
    body = car;
    index = car->index;
}

// Clears the player's input pointer on destruction. HybridDriver deletes the recorder separately.
PlayerDriver::~PlayerDriver(void) {
    input = 0;
}

// Requests gear 0, changes nonzero auto-reverse states to 4, sets last_hit_frame to -1 and clears roughness rumble.
void PlayerDriver::Reset(void) {
    input->SetGear(0);
    if (auto_reverse_state) {
        auto_reverse_state = 4;
    }
    last_hit_frame = -1;
    roughness_rumble = 0.0f;
}

// Per-player tires (gPlayerTires).


extern PlayerTires gPlayerTires[];

// Zeros the three position components and sets all three scale components, a and b to one.
static inline void ResetPart(TireState* x) {
    x->pos[0] = x->pos[1] = x->pos[2] = 0.0f;
    x->scl[0] = x->scl[1] = x->scl[2] = 1.0f;
    x->a = 1.0f;
    x->b = 1.0f;
}

// Copies the vehicle name into the player's tire record and resets all four tire parts.
void InitPlayerTires(HybridDriver* driver) {
    strcpy(gPlayerTires[driver->playerIndex].name, driver->body->def.vehicleName);
    for (int i = 0; i < 4; i++) {
        ResetPart(&gPlayerTires[driver->playerIndex].parts[i]);
    }
}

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

// Syncs the input device's current gear from the car body and saves
// the auto_shifting and auto_clutch flags.
void PlayerDriver::SaveOptions(FieldSaver* saver) {
    SaveField fields[3] = {
        {&autoShift, 1, "auto_shifting"},
        {&autoClutch, 1, "auto_clutch"},
        {0, 0, 0},
    };
    input->SetGear(body->GetGear());
    saver->Save(fields);
}

// With auto reverse on (auto_reverse_state not 0): holding Brake past 0.1 with forward speed under 2 mph (6 mph once
// counting or reversing) counts up from 5 and goes to reversing (3) 29 ticks later or once rolling back over 3 mph;
// otherwise, or with Horn or airTime over 1 s, it goes back to driving (4).
void PlayerDriver::UpdateAutoReverse(void) {
    if (auto_reverse_state == 0) {
        return;
    }
    CarBody* car = body;
    if (car->airTime > 1.0f) {
        auto_reverse_state = 4;
        return;
    }
    f32 brake = input->Brake();
    int horn = input->Horn();
    bool moving = brake > 0.1f;
    f32 d = PSVECDotProduct(&body->mtx.rot.z, &body->vel);
    int steady;
    if (auto_reverse_state == 4) {
        steady = moving && d < Mph(2.0f);
    } else {
        steady = moving && d < Mph(6.0f);
    }
    if (!steady || horn) {
        auto_reverse_state = 4;
    } else if (auto_reverse_state == 4) {
        auto_reverse_state = 5;
    } else if (auto_reverse_state >= 5) {
        if (++auto_reverse_state - 5 == 29) {
            auto_reverse_state = 3;
        }
        if (d < -Mph(3.0f)) {
            auto_reverse_state = 3;
        }
    }
}

// Reads the horn bit for reverse timing and boost. The ball listener needs debug mask 8, which stays clear.
int Recorder::Horn(void) {
    return buf->horn != 0; }

extern u8 gDisableLowSpeedSteeringAssist;
extern u8 gAirliftEnabled;
extern u8 gAirliftHeld;

// Two carbody stubs: fn_8018AE5C returns a zero vector, fn_8018AE54 returns 0.
extern "C" {
RVec3* fn_8018AE5C(CarBody* car);
f32 fn_8018AE54(CarBody* );
}


// Reads the player's controls into the car: steering and roll (negated by race flag 2, mirror mode), throttle (cut by
// the e-brake), brake, pitch, gears, boost; the launch and brake pushes (3+ wheels down); the control lock (frozen,
// tutorial challenge list, impaired); and rumble, of which only push and stallTime reach the motor (see top).
void PlayerDriver::ReadControls(void) {
    RVec3 rx;
    f32 cl;
    RVec3 at;
    int i;
    RVec3 f;
    f32 dir;
    f32 c;
    RVec3 at2;
    f32 rearSlip;
    MatRows spin;
    f32 foreJolt;
    f32 st;
    f32 air;
    f32 sn;
    f32 s;
    CarBody* car;
    f32 wob;
    f32 ax;
    f32 ay;
    f32 az;
    RVec3 w;
    f32 lim;
    f32 targetSpeed;
    RVec3 u;
    int hold;
    f32 sideJolt;
    // Update auto-reverse and forward player steering and throttle inputs to the car.
    UpdateAutoReverse();
    f32 fwd;
    V2 target;
    lbl_8055E51C = PSVECMag(fn_8018AE5C(body));
    u32 flags;
    car = body;
    f32 rough;
    fwd = PSVECDotProduct(&car->vel, &car->mtx.rot.z);
    f32 sp;
    f32 ga;
    f32 engaged = input->IsDigitalThrottle() ? 1.0f : 0.0f;
    f32 sum;
    // Mirror-mode flag (0x2) flips steering and roll direction
    if (!((GetPhysicsRaceOpts()->flags & 2))) {
        dir = 1.0f;
    } else {
        dir = -1.0f;
    }
    input->SetMaxGear(body->GetGearCount());
    gProxerPtr->SortCar(index);
    sp = AbsD(PSVECDotProduct(&body->vel, &body->mtx.rot.z));
    f32 mag;
    f32 initialSteer = 0.0f;
    st = input->Steer(sp);
    body->SetSteering(dir * (initialSteer + st));
    if (input->EBrake() < 0.25f) {
        body->SetThrottle(input->Throttle());
    } else {
        body->SetThrottle(0.0f);
    }
    // A new throttle press: each adds to the crash-recovery pump (crashmode.cpp, single player).
    body->throttle_just_pressed = input->ThrottleJustPressed();
    // The push scale: 1.0 under event flag 0x20000, which no US event has, so 0.5.
    if (GetPhysicsRaceOpts()->type & 0x20000) {
        air = 1.0f;
    } else {
        air = 0.5f;
    }
    // Launch push (the "low-speed steering assist"): 30000 * air * clutch N along the truck from 2 m behind mtx.pos,
    // less when steer * avel.y > 0, plus -0.1 * steer * |steer| of it sideways (gone by 40 mph); reversed in reverse
    // gear under 10 mph, dropped above.
    if (gPhysicsFrame - last_hit_frame > 10 && body->drive_throttle > 0.9f && fwd < Mph(10.0f) &&
        body->groundedWheels >= 3 && !gDisableLowSpeedSteeringAssist) {
        car = body;
        f32 roll;
        f32 m;
        PcAddScaled(&rx, &car->mtx.rot.z.x, &car->mtx.rot.y.x, 0.0f);
        f32 g;
        f32 steer;
        f32 k;
        steer = Clamp(body->SteerAmount(), -1.0f, 1.0f);
        f32 boost = Clamp((body->speed - Mph(4.0f)) / Mph(8.0f), 0.0f, 1.0f);
        f32 low;
        f32 high;
        low = 0.0f;
        high = 1.0f;
        f32 range = high - low;
        f32 pr = steer * -body->avel.y;
        roll = Clamp(pr * -20.0f, 0.0f, 1.0f);
        k = 1.0f - (range * roll) * (steer * steer);
        rx.x *= k;
        rx.y *= k;
        f32 slow;
        rx.z *= k;
        slow = Clamp(1.0f - body->speed / Mph(40.0f), 0.0f, 1.0f);
        g = slow * (-0.1f * (steer * FAbs(steer)));
        rx.x += car->mtx.rot.x.x * g;
        rx.y = rx.y + car->mtx.rot.x.y * g;
        rx.z = rx.z + car->mtx.rot.x.z * g;
        f32 tr = body->drive_clutch;
        m = 30000.0f * air * tr;
        ScaleVector(&rx, rx, m);
        PcAddScaled(&at, &car->mtx.pos.x, &car->mtx.rot.z.x, -2.0f);
        if (body->GetGear() < 0) {
            if (FAbs(fwd) < Mph(10.0f)) {
                ScaleVector(&rx, rx, -1.0f);
            } else {
                ScaleVector(&rx, rx, 0.0f);
            }
        }
        body->AddForceAt(rx, at);
    }
    if (body->groundedWheels >= 3 && input->Brake() > 0.1f) {
        // While braking on the ground: an extra backward force along the car (no turning moment), 3000 * the push
        // scale (`air`) * brake, fading with steering; not when reversing faster than 8 mph.
        f32 forceScale = -3000.0f;
        CarBody* pushed = body;
        f32 lean = pushed->SteerAmount();
        // A build-kind test (game/buildquery.h); always true in retail.
        BuildKind build = BuildMode();
        if (build == kBuildRetail) {
            PcAddScaled(&f, &pushed->mtx.rot.z.x, &pushed->mtx.rot.y.x, 0.0f);
            ScaleVector(&f, f, forceScale * air);
            f32 b = input->Brake();
            f32 q = Sq(lean);
            ScaleVector(&f, f, b);
            q = 1.0f - q;
            ScaleVector(&f, f, q);
            PcAddScaled(&at2, &pushed->mtx.pos.x, &pushed->mtx.rot.z.x, -2.0f);
            if (fwd > -Mph(8.0f)) {
                body->AddForceAt(f, at2);
            }
        }
    }
    // Apply brake, handbrake, air pitch/roll, gear shifting, clutch, and airlift respawn.
    if (auto_reverse_state != 3) {
        body->SetBrake(input->Brake());
    } else {
        body->SetBrake(0.0f);
    }
    body->SetHandbrake(input->EBrake());
    // Air pitch follows the Remote's tilt angle (rjoy.cpp): KPAD acc.x > 0 is pitch_up, so pitchInput < 0, nose up.
    // 45 degrees of tilt is a third of full input; full input needs 135 degrees.
    body->SetPitchInput(input->Pitch());
    body->SetRollInput(dir * input->Roll());
    cl = input->ClutchEngagement();
    // Reverse gear: full throttle once forward speed is under 15 mph (or throttle over 0.6); above that, full brake,
    // and full throttle only under 3500 rpm. (cl = 0 has no effect: the unbound e-brake keeps the clutch at 1.)
    if (input->Reverse() || auto_reverse_state == 3) {
        body->RequestGear(-1);
        car = body;
        if (PSVECDotProduct(&car->vel, &car->mtx.rot.z) < Mph(15.0f) ||
            input->Throttle() > 0.6f) {
            body->SetThrottle(MaxF(1.0f, input->Throttle()));
        } else {
            body->SetBrake(1.0f);
            cl = 0.0f;
            if (body->engineRpm < 3500.0f) {
                body->SetThrottle(MaxF(1.0f, input->Throttle()));
            }
        }
    } else if (autoShift) {
        if (body->driven_wheel_speed > 0.0f || body->GetGear() > 0 ||
            input->Throttle() > 0.5f) {
            body->RequestAutoShift();
        }
    } else {
        body->RequestGear(input->Gear());
        input->SetGear(body->GetGear());
    }
    c = 1.0f - input->EBrake();
    body->SetClutchEngagement(MaxF(cl, c));
    if (gAirliftEnabled && input->Airlift()) {
        int calm;
        calm = NearZero(body->damage);
        if (!gAirliftHeld && (gAirliftEnabled || calm)) {
            RespawnArenaCar(index);
        }
        gAirliftHeld = 1;
    } else {
        gAirliftHeld = 0;
    }
    // Apply boost/horn input, or lock controls when frozen, in menu, or impaired.
    hold = input->Horn();
    if (IsPhysicsFrozen() || IsChalListOpen()) {
        LockControls();
        if (!autoShift) {
            body->RequestGear(0);
            input->SetGear(0);
        }
        body->SetBoostHeld(0);
    } else {
        body->SetBoostHeld(hold);
        if (DbgFlag(8)) {
            IBallListener* listener = static_cast<IBallListener*>(FindAssocEntry(index, 0));
            if (listener) {
                u8 msg[2] = {0};
                msg[0] = input->Horn();
                if (!body->src->State()->impaired) {
                    listener->Input(body, msg);
                }
            }
        }
    }
    if (body->src->State()->impaired) {
        LockControls();
    }
    // Compute 4-frame collision jolt wobble, rear wheel slip, and chassis roughness.
    sideJolt = -PSVECDotProduct(&jolt, &body->mtx.rot.x);
    foreJolt = FAbs(PSVECDotProduct(&jolt, &body->mtx.rot.z));
    if (sideJolt < 0.0f) {
        s = -1.0f;
    } else {
        s = 1.0f;
    }
    sum = 0.0f;
    mag = 0.0f;
    joltHist[gPhysicsFrame % 4] = (sideJolt + s * (0.4f * foreJolt)) * 0.1f;
    for (i = 0; i < 4; i++) {
        f32 h;
        h = joltHist[i];
        sum = sum + h;
        mag += AbsFloat(h);
    }
    wob = (sum > 0.0f ? 1.0f : -1.0f) * mag;
    CarBody* c5;
    int odd;
    f32 gb;
    wob *= joltScale;
    wob *= 0.009f;
    f32 slip3 = body->wheels[3].comp;
    f32 slip2 = body->wheels[2].comp;
    rearSlip = slip2 + slip3;
    rough = PSVECMag(&body->push);
    lim = body->stallTime;
    lim = MinF(1.0f, 10.0f * lim);
    ga = 0.33f * 0.1f * rough + lim;
    roughness_rumble = 0.8f * roughness_rumble + 0.33f * 0.1f * 0.12f * rough;
    gb = roughness_rumble + 0.2f * Clamp(rearSlip, 0.0f, 1.0f);
    fn_8018AE54(body);
    // Rumble: A (bounce, jolt wobble), B (turning), C (ga: push, stall; gb: push, slip); only ga reaches the motor.
    odd = (gPhysicsFrame >> 1) & 1;
    if (!IsPhysicsFrozen() && IsReplayRecording() && !IsChalListOpen() &&
        NearZero(body->damage)) {
        const ValVec3* v;
        f32 buzz;
        f32 str;
        f32 airt;
        c5 = body;
        fmod(gPhysicsTime, 1.0);
        buzz = (0.25f * ga + 0.25f * gb) * (odd ? -1.0f : 1.0f);
        input->SetRumbleA(0.0f, c5->GetBounceZ() * 0.25f, wob + buzz);
        f32 turn;
        c5 = body;
        str = 1.0f;
        str *= Clamp(c5->speed / Mph(10.0f), 0.0f, 1.0f);
        ScaleVector(&w, c5->avel, -0.05f);
        // mag is used a second time here, for the spin vector's length.
        mag = PSVECMag(&w);
        f32 frontGrip;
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
            // The rotation by angle mag about the unit axis (ax, ay, az).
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
        MulVec(&u, v, &spin.x);
        f32 slip1 = c5->wheels[1].comp;
        f32 slip0 = c5->wheels[0].comp;
        frontGrip = MaxF(0.0f, 1.0f - 0.5f * (slip0 + slip1));
        str *= frontGrip;
        ref = 0.1f;
        ref = MaxF(ref, body->speed);
        turn = PSVECDotProduct(&body->vel, &u) / ref;
        turn = Clamp(10.0f * turn, -0.9f, 0.9f);
        sl = Clamp((f32)__fabs(body->SteerAmount()) / 0.25f, 0.0f, 1.0f);
        turn *= sl;
        f32 coefficient = 0.9f;
        airt = MaxF(body->wheels[0].suspensionTravel, 0.0f) + MaxF(body->wheels[1].suspensionTravel, 0.0f);
        str *= MinF(1.0f / In(2.0f) * airt, 1.0f);
        input->SetRumbleB(str, turn, coefficient);
        input->SetRumbleC(ga, gb);
        input->SetRumble(1);
    } else {
        input->SetRumble(0);
    }
    // Update look-back state, clear collision jolt, and refresh the drive target.
    input->Look();
    body->look_back = input->LookBack();
    jolt.x = 0.0f;
    jolt.y = 0.0f;
    jolt.z = 0.0f;
    target.x = 0.0f;
    target.y = 0.0f;
    targetSpeed = 0.0f;
    body->src->GetDriveTarget(&target, &targetSpeed, &flags);
}


// Unused: look_back and mirror_control are never bound, so the live rear-view request stays off.
int Recorder::LookBack(void) {
    return src->LookBack(); }

// Unused: look_left and look_right are never bound, and ReadControls ignores the value it gets here.
f32 Recorder::Look(void) {
    return src->Look(); }

// Passes both rumble C values to the driver. Only the push and stall value reaches the Wii Remote motor.
void Recorder::SetRumbleC(f32 a, f32 b) {
    src->SetRumbleC(a, b); }

// Forwards strength, turn and coefficient to the driver. The controller's rumble B output routine is empty.
void Recorder::SetRumbleB(f32 strength, f32 turn, f32 coefficient) {
    src->SetRumbleB(strength, turn, coefficient);
}

// Sends zero, bounce and wobble plus buzz to the live driver. The rumble A output routine is empty.
void Recorder::SetRumbleA(f32 a, f32 b, f32 c) {
    src->SetRumbleA(a, b, c); }

// Tests the frame's airlift bit. ReadControls skips this query because gAirliftEnabled stays zero.
int Recorder::Airlift(void) {
    return buf->airlift != 0; }

// Unused: auto shifting is always on. Undoes the packet's gear offset for manual shifting: 0 is reverse, 1 neutral.
s32 Recorder::Gear(void) {
    return buf->gear - 1; }

// Repeats the high four bits of the pedals byte in both nibbles and maps the result to clutch engagement from 0 to 1.
f32 Recorder::ClutchEngagement(void) {
    u8 b = buf->pedals;
    return PadRange((u8)((b & 0xF0) | ((b >> 4) & 0xF)), 0.0f, 255.0f, 0.0f, 1.0f);
}

// Maps the current packet's roll byte from 0 through 255 to the range -1 to 1.
f32 Recorder::Roll(void) {
    return PadRange(buf->roll, 0.0f, 255.0f, -1.0f, 1.0f);
}

// Maps the current packet's pitch byte from 0 through 255 to the range -1 to 1.
f32 Recorder::Pitch(void) {
    return PadRange(buf->pitch, 0.0f, 255.0f, -1.0f, 1.0f);
}

// Reads the frame press even when e-braking cuts throttle. The e_brake binding defaults to empty.
int Recorder::ThrottleJustPressed(void) {
    return buf->throttle_just_pressed != 0; }

// Repeats the low nibble of the pedals byte in both halves and maps the byte to handbrake input from 0 to 1.
f32 Recorder::EBrake(void) {
    u8 b = buf->pedals;
    return PadRange((u8)(((b << 4) & 0xF0) | (b & 0xF)), 0.0f, 255.0f, 0.0f, 1.0f);
}

// Maps 16-bit steering from the current packet to the range -3 to 3 and ignores speed.
f32 Recorder::Steer(f32 speed) {
    return PadRange(buf->steer, 0.0f, 65535.0f, -3.0f, 3.0f);
}

// Sends the body's gear count to the live driver, which also clamps its current gear to that limit.
void Recorder::SetMaxGear(int gear) {
    src->SetMaxGear(gear); }

// Returns the saved throttle mode. ReadControls computes engaged from it but never uses that value.
int Recorder::IsDigitalThrottle(void) {
    return cfg[1]; }

// Delays low-speed steering assist for ten frames after a hit. It also needs high throttle and three wheels down.
void PlayerDriver::OnHit(const RVec3* force, const RVec3* at, int kind, u8* other) {
    last_hit_frame = gPhysicsFrame; }

// Copies the car's lap, driven wheel speed and x and z bounce to the physics stats.
void PlayerDriver::Update(void) {
    GetPhysStats()->unk0 = 0;
    GetPhysStats()->lap = GetDeityCarLap(index);
    f32 a = body->driven_wheel_speed;
    GetPhysStats()->driven_wheel_speed = a;
    GetPhysStats()->bounce_x = body->GetBounceX();
    GetPhysStats()->bounce_z = body->GetBounceZ();
}

// 0x20: a human drives this car.
u32 PlayerDriver::Flags(void) { return 0x20; }

// Adds the impulse to the player's accumulated jolt regardless of the contact point, kind or other object.
void PlayerDriver::OnImpulse(const RVec3* impulse, const RVec3* at, int kind, u8* other) {
    jolt += *impulse;
}

// Clears filtered roughness on placement. Its next contribution goes to the ignored second rumble C input.
void PlayerDriver::OnPlaced(void) {
    roughness_rumble = 0.0f; }

// Empty virtual method on the player driver. No game caller was found for this slot.
void PlayerDriver::vf50(void) {}

// Returns steering mode byte zero from the recording setup. No caller reads it through the recorder.
int Recorder::IsDigitalSteer(void) {
    return cfg[0]; }

// Returns the saved brake mode in slot two. The game queries the physical driver only when saving it.
int Recorder::IsDigitalBrake(void) {
    return cfg[2]; }
