// The physics task (phob = physics object): builds the race's objects (gPhobTypes) from the world's init stream, then
// steps them in ticks of 1/59.94 s (16683 us). Each frame UpdateWorld calls physics.cpp PhysicsGetStatePacked:
// PhysicsUpdate (it runs RunPhysicsTicks) until gPhysicsFrame moves on (once if paused or in slow motion), then
// PackPhysicsState. Ticks: in real time those the clock is behind (0 to 8 a call, so 1 to 8 a frame; 9 or more behind,
// 142 ms, runs 8, drops the rest). Only the camera circling a crash slows play to 1/3 speed (one view, no replay).
// The first slow frame starts with a tick. Each slow frame adds its time (at most 50 ms) toward the 50.049 ms ticks,
// keeping the rest. Paused frames run one tick (HOME, menus, popups, restart, replay pause). Race-end fade runs on.
// A tick (UpdatePhysicsTick) always runs fade, pause request, damage slots, held effects, music, popup pause and height
// deforms; unpaused also green flag, terrain morphs, race rules (UpdateArenaMaster), AI, players' input, collisions,
// car bodies and active objects, weather, lap crossings, gPhysicsFrame + 1. Paused, the green flag and lap checks
// are skipped and UpdatePhysDrivers only stops rumble. Packet: time, serial (up at each reset and post-race: the world
// resets), each view's car, camera and button event, object poses, standings (deity = race controller), damage, terrain
// morphs, msgs (AppendPhysMsg: last tick only), events (AppendPhysEvent: since the last packet). Views: one per player,
// 1 in replays and loading tips. A - Button press queued from a race could open debug replay (1 tick a frame). Unused:
// fast forward, movies, screenshots, triple ticks, profiling, packet playback, network, freeze, controller swaps, car
// setups, history, morph test. Talks to: physics, physdriver, aidriver, carbody, deity, cammgr, world.
#include "game/round.h"
#include <stddef.h>
#include "game/prof.h"
#include "game/menumus.h"
#include "game/world.h"
#include "game/actseq.h"
#include "game/awards.h"
#include "game/trackobj.h"
#include "game/heightfld.h"
#include "game/sound.h"
#include "game/popup.h"
#include "game/treehit.h"
#include "game/weather.h"
#include "game/ground.h"
#include "game/carinfo.h"
#include "game/psys.h"
#include "game/random.h"
#include "game/ball.h"
#include "game/boostman.h"
#include "game/dmginfo.h"
#include "game/crashmode.h"
#include "game/alarm.h"
#include "game/garagetweak.h"
#include "game/collisionsound.h"
#include "game/blimpcam.h"
#include "game/corners.h"

struct StatePacket;
#include "game/sphcoll.h"
#include "game/cscript.h"
#include "game/amaster.h"
#include "game/aidriver.h"
#include "game/carbody.h"
#include "game/updlist.h"
#include "game/carelem.h"
#include <string.h>
#include "game/common.h"
#include "game/panelvol.h"
#include "game/pathman.h"
#include "game/physcol.h"
#include "game/obstacles.h"
#include "game/phoblist.h"
#include "game/memstream.h"
#include "game/jumpcam.h"
#include "game/mgroup.h"
#include "game/vecmul.h"
#include "game/physreplay.h"
#include "game/csreplay.h"
#include "game/interlude.h"
#include "game/recordmgr.h"
#include "game/vmem.h"
#include "game/league.h"
#include "game/cammgr.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/rjoy.h"
#include "game/sysupdate.h"
#include "game/stub16.h"
#include "game/cmdline.h"
#include "game/kernel.h"
#include "game/mem.h"
#include "game/gx.h"
#include "game/log.h"
#include "game/dbgflag.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/statepacket.h"
#include "game/wheel.h"
#include "game/raceopts.h"
#include "game/physstate.h"
#include <revolution/MTX/vec.h>
#include "game/collvol.h"
#include "game/rigid.h"
#include "game/springcar.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/swap.h"
#include <math.h>
#include "game/cartypes.h"
#include "game/deity.h"
#include "game/physdriver.h"
#include "game/obstshape.h"
#include "game/soevent.h"
#include "game/stub7.h"
#include "game/tirelist.h"

int IsPlaybackFinished(void);
int PhysCollideCheckRay(const RVec3* from, const RVec3* to, RVec3* outPos, RVec3* outNormal, s32* outSurf,
                        CollVolume** outBody, CollVolume** list, int n, int (*filter)(s32 id));
void ResetWorldMorphs(void);
  // deity.cpp
  // camera manager start-up; the callee ignores the view count
void StopAllRumble(void);


struct RPacket;
struct PhysClock {
    // Starts the physics clock ready to synchronize on a real-time tick, with the last sample time cleared.
    PhysClock(void) { Reset(); }
    // Requests a clock resync and clears f10 and last. The frame and base are set when the clock resyncs.
    void Reset(void) {
        resync = 1;
        f10 = 0;
        last = 0;
    }
    // The physics frame and time in microseconds at the last resync.
    s32 frame;   // offset 0x0
    // f4 is never accessed; f10 is only cleared.
    s32 f4;      // offset 0x4
    s64 base;    // offset 0x8
    s32 f10;     // offset 0x10
    // Set: the next real time call takes frame and base afresh.
    u8 resync;   // offset 0x14
    // GetMicroseconds at the last slow motion call.
    s64 last;    // offset 0x18
};

struct HistEntry {
    // Nothing ever fills an entry, so name stays empty; time would expire it after 5 s.
    char name[0x100];  // offset 0x0
    f32 time;          // offset 0x100
    // Never accessed.
    s32 f104;          // offset 0x104
};

struct ViewMsg {
    // Latest button event: type (0 view, 1 car info, 2 race info, 3 mirror, 4 d-pad) << 16 | d-pad index.
    u32 id;     // offset 0x0
    // Goes up with each event, so a reader can tell a new one.
    s32 count;  // offset 0x4
};

struct PhobType {
    // A type of 0 ends the table.
    u32 type;               // offset 0x0
    // What GetMessageSizeOfType returns for the type, in bytes.
    s32 size;               // offset 0x4
    // NULL if the type cannot be created this way.
    CollVolume* (*create)(void);  // offset 0x8
};

struct IdealLineRes;

// The utility line follower (idealline.cpp, 0x68).
#include "game/idealline.h"

#include "game/netcar.h"

#include "game/phobstatic.h"

struct BodyDesc;

// A rigid body whose shape can be mutated at run time (mutphob.cpp).
#include "game/mutphob.h"
#include "game/trailer.h"

IdealFollower* gUtilCenterLine;
s32 gRandomSeeds4[2];
s32 gRandomSeeds3[2];
s32 gRandomSeeds5[2];
s32 gPhysPlayerCount;  // car count
CollVolume** gPhobArray;
s32 gPhobCount;
s32 gNextPhob;
s32 gPlayerViewCount;
s32 gPhysViewCount;
s32 gPhysMessageSerial;
u8 gCarSetupsPending;
StatePacket* gPhysMessage;
BodyDesc* gCurrentPhobMsg;
s32 gFramesSincePause;
u8 gPhysFreezeRequest;  // only ever cleared: the game never sets it, so gPhysFrozen stays 0
u8 gPhysFrozen;
u8 gChalListOpenRequest;
u8 gChalListOpen;
f32 gPhysicsTickAlpha;
// Fills two seeds modulo 30000 from a rolling counter plus the current
// millisecond clock, advancing the counter by 0x9947 and 0x2F1CD.
void MakeRandomSeeds(s32* out) {
    static s32 seed;
    s32 t = GetMilliseconds();
    out[0] = (seed + t) % 30000;
    seed += 0x9947;
    t = GetMilliseconds();
    out[1] = (seed + t) % 30000;
    seed += 0x2F1CD;
}

s32 gActivePhobCount;

s32 gWorldMorphTestIndex = -1;

s32 gPlayerCarIndices[kWorldViewSlots];  // view -> car
ViewMsg gPlayerButtonEvents[kWorldViewSlots];
PhysStats gPhysStats;
f32 gWorldMorphWeights[75];
f32 gPrevWorldMorphWeights[76];
CarBody* gRaceCarRecs[kRaceCarSlots];
PhysClock gPhysicsClock;
EventQueue gPhysMsgBuffer;
struct MsgBuf2 {
    // Only its size is ever touched: set to 0 each tick and at race setup.
    EventQueue queue;  // offset 0x0
    // Never accessed.
    s32 f1004;        // offset 0x1004
};

EventQueue gPhysEventBuffer;
MsgBuf2 gPhysicsTickMessageBuffer;
HistEntry gPhysMessageHistory[8];
CollVolume* gActivePhobs[0x200];

// Rebuilds gActivePhobs from gPhobArray with the phobs that are active rigid bodies, counting them in gActivePhobCount.
void CollectActivePhobs(void) {
    int i;
    gActivePhobCount = 0;
    for (i = 0; i < gPhobCount; i++) {
        CollVolume* p = gPhobArray[i];
        if (p->IsActive() && p->IsRigidBody()) {
            gActivePhobs[gActivePhobCount++] = p;
        }
    }
}

// For morph indices 0 through 74, the reset clears the current and
// previous weights and sets height morph weight and speed to zero.
void ResetWorldMorphs(void) {
    int i;
    for (i = 0; i < 75; i++) {  // terrain morph weights
        gPrevWorldMorphWeights[i] = 0.0f;
        gWorldMorphWeights[i] = 0.0f;
        SetHeightMorphWeight(i, 0.0f);
        SetHeightMorphSpeed(i, 0.0f);
    }
}

// Calls StopRumble for all four channels, from zero through three.
void StopAllRumble(void) {
    int i;
    for (i = 0; i < 4; i++) {
        StopRumble(i);
    }
}

// Applies gPhysicsPauseRequest: a pause stops all rumble (if not already paused) and sets gPhysicsPaused, a resume
// clears it, except a resume during replay playback that has finished is dropped. The request is cleared.
void ApplyPhysicsPauseRequest(void) {
    if (gPhysicsPauseRequest == kPauseReqResume && IsReplayPlaying() && IsPlaybackFinished()) {
        gPhysicsPauseRequest = kPauseReqNone;
    }
    switch (gPhysicsPauseRequest) {
    case kPauseReqPause:
        if (!gPhysicsPaused) {
            StopAllRumble();
        }
        gPhysicsPaused = 1;
        break;
    case kPauseReqResume:
        gPhysicsPaused = 0;
        break;
    }
    gPhysicsPauseRequest = kPauseReqNone;
}

// When entry 0 has a name, drops it (shifts the rest of gPhysMessageHistory down, clears the last) if gPhysicsTime is
// more than 5.0f past its time or before it, or when force is set and the last slot is in use. No entry is ever
// filled (see HistEntry), so it never drops one.
void ExpireOldestHistEntry(int force) {
    if (gPhysMessageHistory[0].name[0]) {
        if (gPhysicsTime > gPhysMessageHistory[0].time + 5.0f || gPhysicsTime < gPhysMessageHistory[0].time ||
            (force && gPhysMessageHistory[7].name[0])) {
            int i;
            for (i = 0; i < 7; i++) {
                gPhysMessageHistory[i] = gPhysMessageHistory[i + 1];
            }
            memset(&gPhysMessageHistory[7], 0, sizeof(HistEntry));
        }
    }
}

// For one phob per call, in turn (gNextPhob, wrapping at gPhobCount), rebuilds a rigid body's rotation axes: y becomes
// z cross x, x and y are normalized and z becomes x cross y. UpdatePhysicsTick calls it each stepped tick.
void NormalizeNextPhob(void) {
    CollVolume* p;
    if (gNextPhob >= gPhobCount) {
        gNextPhob = 0;
    }
    p = gPhobArray[gNextPhob];
    if (p && p->IsRigidBody()) {
        ValVec3 z;
        ValVec3 y;
        ValVec3 x;
        x.Set(p->mtx.rot.x.x, p->mtx.rot.x.y, p->mtx.rot.x.z);
        z.Set(p->mtx.rot.z.x, p->mtx.rot.z.y, p->mtx.rot.z.z);
        PSVECCrossProduct(&z, &x, &y);
        PSVECNormalize(&x, &x);
        PSVECNormalize(&y, &y);
        PSVECCrossProduct(&x, &y, &z);
        p->mtx.rot.x = x;
        p->mtx.rot.y = y;
        p->mtx.rot.z = z;
    }
    gNextPhob++;
}

// Samples the fence ropes (there are none: no shipped obstacle is a wobble pole), steps the car bodies and updatables,
// updates each active phob and calls the empty PhysReplayRecordBodies; packet playback (never on) would process the
// replay data instead of all that. Then calls PostUpdate on each active phob.
void UpdatePhobs(void) {
    int i;
    if (!IsPhysicsPacketPlayback()) {
        SampleFenceRopes();
        StepCarBodies();
        UpdateUpdatables();
        for (i = 0; i < gActivePhobCount; i++) {
            gActivePhobs[i]->Update();
        }
        PhysReplayRecordBodies(gPhobArray, gPhobCount);
    } else {
        ProcessReplayData(gPhobArray, gPhobCount);
    }
    for (i = 0; i < gActivePhobCount; i++) {
        gActivePhobs[i]->PostUpdate();
    }
}

// When gCarSetupsPending is set, applies the car setup (ApplySetup) to each race car record that exists, then clears
// the flag. Nothing sets it (only cleared), so the tick's call does nothing.
void ApplyPendingCarSetups(void) {
    if (gCarSetupsPending) {
        int i;
        for (i = 0; i < kRaceCarSlots; i++) {
            CarBody* race_car = GetRaceCarRec(i);
            if (race_car) {
                race_car->ApplySetup();
            }
        }
        gCarSetupsPending = 0;
    }
}

// One tick of 1/59.94 s (see top): steps the fade, applies the pause request, runs damage slots, music, popup pause and
// more; unpaused, also green flag, terrain morphs, race rules, AI, drivers, collisions, objects, weather, lap crossings
// and gPhysicsFrame + 1. Paused, UpdatePhysDrivers only stops rumble. A screenshot counts as paused (Unused: see top).
void UpdatePhysicsTick(void) {
    int busy;
    int net;
    PhysicsUpdateFade();
    ApplyPhysicsPauseRequest();
    gFramesSincePause = gPhysicsPaused ? 0 : gFramesSincePause + 1;
    UpdateDebugCamera(1);
    gPhysFrozen = gPhysFreezeRequest;
    gChalListOpen = gChalListOpenRequest;
    ExpireOldestHistEntry(0);
    const u8 saved = gPhysicsPaused;
    busy = IsTakingScreenshot();
    if (busy) {
        gPhysicsPaused = 1;
    }
    const u8 paused = gPhysicsPaused;
    gPhysMsgBuffer.size = 0;
    NetworkPhysicsPreStep();
    ProcessGreenFlagActivation();
    UpdateJumpCams();
    UpdateDamageSlots();
    ReplayHeldEffects();
    UpdateMusicState();
    UpdatePopupPause();
    if (paused) {
        UpdateHeightDeforms();
    }
    net = IsPhysicsPacketPlayback();
    // Step terrain morphs, AI, drivers, collisions, and weather unless paused outside playback.
    if (net || !paused) {
        for (int i = 0; i < 75; i++) {
            SetHeightMorphSpeed(i, kFramesPerSecond * (gWorldMorphWeights[i] - gPrevWorldMorphWeights[i]));
            gPrevWorldMorphWeights[i] = gWorldMorphWeights[i];
        }
        s32 k = gWorldMorphTestIndex;
        if (k >= 0 && k < 75) {
            f32 now = gPhysicsTime;
            f32 sn = sin(2.0f * M_PI * (0.25f * now));
            SetWorldMorphWeight(k, 0.5f + 0.5f * sn);
        }
        ProcessAlarmEvents();
        if (!IsInterludePlaying()) {
            UpdateArenaMaster();
        }
        debug_event();
        UpdateActionSequencesAndRumble();
        UpdateHeightDeforms();
        if (!net) {
            if (!IsInterludePlaying()) {
                UpdateAICarStates();
            }
        } else {
            UpdateProxer();
        }
        NormalizeNextPhob();
        gPhysicsTickMessageBuffer.queue.size = 0;
        ApplyPendingCarSetups();
        UpdatePhysDrivers(kFrameTime);
        CollectActivePhobs();
        if (!net) {
            CollidePhobs(gActivePhobs, gActivePhobCount);
        }
        UpdatePhobs();
        for (int i = 0; i < gPhobCount; i++) {
            RigidBody* c = gPhobArray[i]->GetRigidBody();
            if (c) {
                c->nImp = 0;
            }
        }
        gExternalImpulseCount = 0;
        UpdateWeatherEffects();
    } else {
        UpdatePhysDrivers(kFrameTime);
    }
    // Check lap crossings, advance the physics frame when unpaused, and restore screenshot pause.
    ProcessLapCrossings();
    NetworkPhysicsPostStep();
    if (!paused) {
        NotifyPhysicsStep();
        SetPhysicsFrame(gPhysicsFrame + 1);
    }
    ProfAdvancePhysicsTick();
    if (busy) {
        gPhysicsPaused = saved;
    }
}

// Returns 1 for camera modes 0x13, 0x15, 0x18, 0x1A and 0x1F, else 0; PackPhysicsState tests view 0's mode with it.
int IsSingleViewCameraMode(s32 x) {
    switch (x) {
    case 0x13:
    case 0x15:
    case 0x18:
    case 0x1A:
    case 0x1F:
        return 1;
    }
    return 0;
}

// Reverses the four bytes of type in a shared static string buffer, leaving the fifth byte zero.
char* FourCCToString(u32 type) {
    static char text[5];  // the four characters and the terminator (the callers print it with %s)
    *(u32*)text = type;
    Swap(text[0], text[3]);
    Swap(text[1], text[2]);
    return text;
}

// The NCAR factory would create a network car, but race setup supplies no remote car descriptors.
CollVolume* CreateNetCarInstance(void) { return new ("NetCar") NetCar; }

// The STAT factory would create a static physics object. No race setup message selects it.
CollVolume* CreatePhobStatic(void) { return new ("PhobStatic") PhobStatic; }

// Creates the physics wheel for one of the five WHLP messages sent during race setup.
CollVolume* CreateWheelPhob(void) { return new ("WheelPhob") Wheel; }

// Creates a mutable physics body for each of the 64 MUTP slots reserved at race setup.
CollVolume* CreateMutablePhob(void) { return new ("MutablePhob") MutPhob; }

CollVolume* BuildLocalPlayerCar(void);

PhobType gPhobTypes[] = {
    {'CAR ', 0xFA8, 0},
    {'PCAR', 0xFA8, BuildLocalPlayerCar},
    {'ACAR', 0xFA8, CreateAICar},
    {'NCAR', 0xFA8, CreateNetCarInstance},
    {'TRLR', 0xFA8, CreateTrailer},
    {'STAT', 0, CreatePhobStatic},
    {'BALL', 0x34, CreateBall},
    {'WHLP', 0x44, CreateWheelPhob},
    {'OBST', 0x34, CreateTrackObstacle},
    {'Panl', 0x40, CreatePanelVolume},
    {'FGPL', 0x34, 0},
    {'MUTP', 0x40, CreateMutablePhob},
    {0, 0, 0},
};

// The lookup returns the first matching four-character type or null
// when it reaches the entry with type zero.
PhobType* FindPhobType(u32 type) {
    PhobType* t;
    for (t = gPhobTypes; t->type; t++) {
        if (t->type == type) {
            return t;
        }
    }
    return 0;
}

// Makes the phob for a description: looks its kind up in gPhobTypes, creates it, sets its draw state offset to pos and
// runs Init(message), with gCurrentPhobMsg set meanwhile. An unknown kind, a kind without a create function (CAR,
// FGPL) or a failed create is fatal (GamePanic). Returns the phob.
CollVolume* CreatePhobOfType(BodyDesc* message, s32 pos) {
    CollVolume* p = 0;
    PhobType* t;
    gCurrentPhobMsg = message;
    t = FindPhobType(message->kind);
    if (t) {
        if (t->create) {
            p = t->create();
            if (p) {
                p->SetStatePacketOffset(pos);
                p->Init(message);
            } else {
                GamePanic("Can't create phobtype %s", FourCCToString(message->kind));
            }
        } else {
            GamePanic("Creating phobtype %s is forbidden", FourCCToString(message->kind));
        }
    } else {
        GamePanic("Can't find phobtype %s", FourCCToString(message->kind));
    }
    gCurrentPhobMsg = 0;
    return p;
}

// Forwards the ray, hit outputs and filter to PhysCollideCheckRay with the active physics object list and count.
int CheckRayActivePhobs(const RVec3* from, const RVec3* to, RVec3* hit, RVec3* n, s32* tri, CollVolume** body,
                        int (*filter)(s32)) {
    return PhysCollideCheckRay(from, to, hit, n, tri, body, gActivePhobs, gActivePhobCount, filter);
}

// Casts a ray from pos straight down 1000.0f against the active phobs and the static collision (filter may skip
// surfaces); on a hit writes the hit y to *outY and the normal and surface to outN and outTri when not null, returns 1.
int GetGroundHeightAndNormal(const RVec3* pos, f32* outY, RVec3* outN, s32* outTri, int (*filter)(s32)) {
    RVec3 below;
    RVec3 hit;
    RVec3 n;
    s32 tri;
    CollVolume* body;
    below.Set(pos->x, pos->y - 1000.0f, pos->z);
    if (CheckRayActivePhobs(pos, &below, &hit, &n, &tri, &body, filter)) {
        *outY = hit.y;
        if (outN) {
            *outN = n;
        }
        if (outTri) {
            *outTri = tri;
        }
        return 1;
    }
    return 0;
}

// Appends the volume to gPhobArray and calls PhysReplayAddBody only if the volume is a rigid body.
void AddPhob(CollVolume* p) {
    gPhobArray[gPhobCount++] = p;
    if (p->IsRigidBody()) {
        PhysReplayAddBody(p);
    }
}

// Sorts a phob description into a creation pass: 0 for the car kinds ('CAR ', 'PCAR', 'ACAR', 'NCAR'), 2 for an 'OBST'
// of type kObstPhysMesh, 1 for the rest.
int HandlePhobMessageType(BodyDesc* message) {
    u32 t = message->kind;
    int car = t == 'CAR ' || t == 'PCAR' || t == 'ACAR' || t == 'NCAR';
    if (car) {
        return 0;
    }
    if (t == 'OBST' && ((ObstacleDesc*)message)->type == kObstPhysMesh) {
        return 2;
    }
    return 1;
}

// Reads the next record of the phob stream: an s32 draw state offset (negative ends the list: returns 0), then the
// BodyDesc of m->size bytes. Creates the phob only when HandlePhobMessageType gives this pass (0 cars, 1 the rest, 2
// physics-mesh obstacles), else *out is 0; returns 1.
int ReadNextPhob(MemStream* stream, CollVolume** out, int pass) {
    s32 pos;
    BodyDesc* m = 0;
    s32 at;
    CollVolume* r;
    MemStreamReadS32(stream, &pos);
    if (pos < 0) {
        return 0;
    }
    at = GetStreamPosition(stream);
    MemStreamMap(stream, (void**)&m, sizeof(BodyDesc));
    SetMemoryStreamPosition(stream, at);
    MemStreamMap(stream, (void**)&m, m->size);
    if (pass == HandlePhobMessageType(m)) {
        r = CreatePhobOfType(m, pos);
    } else {
        r = 0;
    }
    *out = r;
    return 1;
}

// Appends the type byte and data only if the new queue size stays below 0x1000. An exact fit is skipped.
void AppendMessageData(EventQueue* queue, u8 type, const void* data, u32 bytes) {
    if (bytes + queue->size + 1 < 0x1000) {
        queue->data[queue->size] = type;
        memcpy(queue->data + queue->size + 1, data, bytes);
        queue->size = bytes + queue->size + 1;
    }
}

s64 GetPhysClockDeviation(PhysClock* clock);

// How many ticks one PhysicsUpdate runs (see top). Live: in real time, the 16683 us ticks the clock is behind,
// rounded, 0 to 8 (beyond 8 either way the clock resyncs and the next call runs 1); in slow motion, the whole ticks of
// elapsed time at 3 x 16683 us each, the fraction kept in gPhysicsTickAlpha; paused, 1. Other branches: see top.
int GetPhysicsTicksToRun(PhysClock* clock) {
    int n;
    bool fixed;
    s32 mode;
    if (OptProfile()) {
        return 1;
    }
    if (ShouldFastForwardScriptPhysics()) {
        return 10;
    }
    if (UseScriptMovieTickRate()) {
        return 1;
    }
    // Slow-motion mode accumulates fractional physics ticks in gPhysicsTickAlpha from elapsed microseconds.
    if (GetPhysicsSpeedMode() == kPhysicsSlowMotion) {
        f32 speed = GetSlowMotionScale();
        s64 now = GetMicroseconds();
        s32 d = (s32)(now - clock->last);
        f32 tick;
        int ti;
        d = MaxI(d, 0);
        d = MinI(d, 50000);
        tick = 16683.0f * speed;
        clock->last = now;
        ti = Round(tick);
        if (!gPhysicsPaused) {
            gPhysicsTickAlpha += (f32)d / (f32)(ti < 1 ? 1 : ti);
        }
        f32 acc = gPhysicsTickAlpha;
        n = (int)acc;
        gPhysicsTickAlpha = acc - n;
        clock->resync = 1;
        return gPhysicsPaused ? 1 : n;
    }
    gPhysicsTickAlpha = 1.0f;
    if (DbgFlag(0x600)) {
        clock->resync = 1;
        return 3;
    }
    n = 1;
    mode = GetPhysicsSpeedMode();
    fixed = gPhysicsPaused || mode != kPhysicsRealTime;
    if (mode == kPhysicsFastForward) {
        s32 f = gPhysicsFrame;
        n = 10;
        if ((u8)f < 0x80 && (u8)(f - 10) > 0x80) {
            BusyWaitMilliseconds(20);
        }
    }
    // Convert the clock difference to ticks. Playback, network and local races have different catch-up limits.
    if (!fixed) {
        if (clock->resync) {
            clock->frame = gPhysicsFrame;
            clock->base = (GetMicroseconds() + 0x2000) & ~(s64)0x3FFF;
            clock->resync = 0;
        } else {
            n = ((s32)GetPhysClockDeviation(clock) + 8341) / 16683;
            if (IsPhysicsPacketPlayback()) {
                if ((n < 0 ? -n : n) > 10) {
                    clock->resync = 1;
                }
                n = MaxI(n, 0);
                n = MinI(n, 4);
            } else if (IsNetworkSessionActive()) {
                if (n > 12) {
                    n = 12;
                }
            } else {
                if (n > 8) {
                    clock->resync = 1;
                }
                if (n < -8) {
                    if (n < -16) {
                        DebugPrint("phystask: hey, I needed to do %d ticks. ", n);
                        DebugPrint("phystask: deviation is %I64d usec", GetPhysClockDeviation(clock));
                        DebugPrint("phystask: tick->usec is %I64d usec",
                                    clock->base + (s64)(gPhysicsFrame - clock->frame) * 16683);
                        DebugPrint("phystask: hires time is %I64d usec", GetMicroseconds());
                    }
                    clock->resync = 1;
                }
                n = MaxI(n, 0);
                n = MinI(n, 8);
            }
        }
    } else {
        clock->resync = 1;
    }
    return n;
}

// Returns current microseconds minus the clock base advanced by 16683 microseconds per elapsed physics frame.
s64 GetPhysClockDeviation(PhysClock* clock) {
    s64 e = clock->base + (s64)(gPhysicsFrame - clock->frame) * 16683;
    return GetMicroseconds() - e;
}

// Converts clock error to whole ticks for the packet timeout, truncating toward zero at 16683 microseconds per tick.
s32 GetPhysicsTickDeviation(PhysClock* clock) { return GetPhysClockDeviation(clock) / 16683; }

// A replayed print event. Nothing in the game records one (PhobPrint and PhysReplayRecordMessage are empty), so the
// second word is never seen in use; `pad` says only that.
struct PhobPrintMessage {
    u16 length;    // offset 0x0: bytes of text
    u16 pad;
    char text[1];  // offset 0x4
};

// Replay handler for a print event: a 16-bit length, a second 16-bit word, then the text. Returns the length + 4.
s32 HandlePhobPrintEvent(u8* data, s32) {
    const PhobPrintMessage* message = (const PhobPrintMessage*)data;
    PhobPrint(message->text);
    return message->length + 4;
}

// CollShape::DrawDebug (slot 0x4C of the sphcoll shape tables) is empty in the game; the debug format string below
// is all that is left of its body.
static char kPhysTaskDumpCarsFormat[] = "PhysTaskDumpCars: %2d - (%3.2f, %3.2f, %3.2f) tri %d";
// Empty base hook. Only SphereGroup's unused debug draw would call this slot on its children.
void CollShape::DrawDebug(void) {}

// Unused base notification hook. It ignores the contact data and leaves the volume unchanged.
void CollVolume::Notify(const RVec3* v, const RVec3* at, int kind, void* c, void* by) {
}  // empty; in every collision vtable

// Returns the shared lap, driven-wheel speed and bounce readings copied into the physics state packet.
PhysStats* GetPhysStats(void) { return &gPhysStats; }

// Returns the shared racing line follower used for start positions and other track queries.
IdealFollower* GetUtilCenterline(void) { return gUtilCenterLine; }

// Returns the physics view count, which can drop to one even with multiple players.
s32 GetPhysViewCount(void) { return gPhysViewCount; }

// Swaps cars a and b: views showing one now follow the other (gPlayerCarIndices and SetCameraNextTarget), the two
// SpringCars trade controllers (ctl), def.type and type, and each car's setup type is set to its new def.type.
// Unused: UpdatePhysicsState would run it for a pending swap, but nothing sets gPendingControllerSwap (physics.cpp).
void SwapCarControllers(int a, int b) {
    s32 ma;
    s32 mb;
    IDriver* xa;
    int i;
    IDriver* xb;
    s32* slot;
    SpringCar* race_car;
    SpringCar* rb;
    s32 ka;
    s32 kb;
    slot = gPlayerCarIndices;
    for (i = 0; i < kWorldViewSlots; i++, slot++) {
        if (a == *slot) {
            *slot = b;
            SetCameraNextTarget(b, i);
        } else if (b == *slot) {
            *slot = a;
            SetCameraNextTarget(a, i);
        }
    }
    race_car = (SpringCar*)GetRaceCarRec(a);
    rb = (SpringCar*)GetRaceCarRec(b);
    ka = race_car->def.type;
    kb = rb->def.type;
    ma = race_car->type;
    mb = rb->type;
    xb = rb->ctl;
    xa = race_car->ctl;
    race_car->SetController(0);
    rb->SetController(0);
    race_car->SetController(xb);
    rb->SetController(xa);
    race_car->def.type = kb;
    rb->def.type = ka;
    race_car->type = mb;
    rb->type = ma;
    SetCarSetupType(a, kb);
    SetCarSetupType(b, ka);
}

// Stores the indexed world morph weight and sends the same value to the height field.
void SetWorldMorphWeight(int i, f32 weight) {
    gWorldMorphWeights[i] = weight;
    SetHeightMorphWeight(i, weight);
}

// Clears current and previous world morph weights and resets all 75 terrain morph weights and speeds.
void PhysTaskResetMorphs(void) { ResetWorldMorphs(); }

// Seeds random streams 4, 3 and 5 in that order from their respective stored pairs.
static inline void Seeds(void) {
    SeedRandomGenerator(4, gRandomSeeds4[0], gRandomSeeds4[1]);
    SeedRandomGenerator(3, gRandomSeeds3[0], gRandomSeeds3[1]);
    SeedRandomGenerator(5, gRandomSeeds5[0], gRandomSeeds5[1]);
}

// Sets up race physics on an init request: resets the managers, random seeds and views, loads the track mesh and the
// race systems, builds the physics objects in three passes (cars, the rest, physics-mesh obstacles), then replay,
// collision, cameras and the "PhysMessage" packet, and ends with ResetRacePhysics.
void InitializeRacePhysics(MemBuffer* bodies) {
    int i;
    MemStream* s;
    int pass;
    // Reset core managers, RNG seeds, centerline follower, and player view slots.
    ClearUpdateList();
    gCarElemCount = *GetPhysicsSeed();
    CreateCarManagers();
    InitializeCrashMode();
    InitializePathManager();
    InitUpdatables();
    KeepSystemAlive();
    InitReplayFlags();
    MakeRandomSeeds(gRandomSeeds4);
    MakeRandomSeeds(gRandomSeeds3);
    MakeRandomSeeds(gRandomSeeds5);
    gUtilCenterLine = new ("util_centerline") IdealFollower(0, 0);
    memset(gPhysMessageHistory, 0, sizeof(gPhysMessageHistory));
    Seeds();
    for (i = 0; i < kWorldViewSlots; i++) {
        gPlayerCarIndices[i] = -1;
        memset(&gPlayerButtonEvents[i], 0, sizeof(ViewMsg));
    }
    gPhysPlayerCount = LeagueGetPlayerCount();
    gNextPhob = 0;
    KeepSystemAlive();
    // Load track geometry, collision/audio/FX subsystems, awards, arena master, and track solution.
    ResetPhysReplay();
    InitPhobList();
    InitializeCollisionSoundManager();
    LoadTrackMesh();
    InitializeTireList();
    OnRacePhysicsInit();
    InitializeAlarmEvents();
    InitializeDamageInfo();
    InitCarBodyModule();
    LoadGarageValues();
    InitDeity(GetPhysicsRaceOpts());
    KeepSystemAlive();
    ClearInterludeState();
    LoadGoalLineSound();
    InitializeSoundEffects();
    PSysBegin();
    LoadSoEvents();
    ClearMutPhobs();
    LoadMorphAndRegionData();
    InitializeRumbleSound();
    InitAwards();
    LoadPopupDefinitions();
    KeepSystemAlive();
    CreateBoostManager();
    LoadArenaMaster();
    FinishTrackObjects();
    gPhobArray = new ("phob_list") CollVolume*[0x200];
    LoadTrackSolution();
    for (i = 0; i < kRaceCarSlots; i++) {
        gRaceCarRecs[i] = 0;
    }
    gChalListOpenRequest = 0;
    gChalListOpen = 0;
    gPhysFreezeRequest = 0;
    gPhysFrozen = 0;
    gPhobCount = 0;
    gPhysicsTickMessageBuffer.queue.size = 0;
    gPhysMsgBuffer.size = 0;
    gPhysEventBuffer.size = 0;
    // Rewind the object stream for each of three passes before setting up replay, cameras and state packets.
    s = CreateMemStream(bodies);
    InitializeCornerPool();
    KeepSystemAlive();
    for (pass = 0; pass < 3; pass++) {
        CollVolume* p;
        ResetMemStreamPosition(s);
        while (ReadNextPhob(s, &p, pass)) {
            if (p) {
                AddPhob(p);
            }
        }
    }
    KeepSystemAlive();
    DeleteMemStream(s);
    CreateReplay();
    StartTrackCollision();
    KeepSystemAlive();
    AllocExternalImpulseTable(0x200);
    int n = gPhysPlayerCount;
    gPhysMessageSerial = 0;
    gPhysViewCount = gPlayerViewCount = MaxI(n, 1);
    InitializeCameraManager(gPhysViewCount);
    gPhysMessage = (StatePacket*)MemAlloc("PhysMessage", gPhysMessageSize + offsetof(StatePacket, phobs));
    InitObstacleParticles();
    KeepSystemAlive();
    StoreCenterLineLength();
    InitInterlude();
    gPhysicsClock.Reset();
    InitializeWeatherSounds();
    ActSeqResetAll();
    PhysReplayInstallEventHandler(kReplayPhobPrint, HandlePhobPrintEvent);
    Seeds();
    KeepSystemAlive();
    ResetRacePhysics();
}

// Calls the empty DeityEnterPostRace, sets the packet replay flag and increments the serial. Playback stays off.
void EnterPostRacePhysics(void) {
    DeityEnterPostRace();
    EnablePhysicsReplay();
    gPhysMessageSerial++;
}

// Calls PostRace on each volume in gPhobArray in index order.
void PostRacePhobs(void) {
    int i;
    for (i = 0; i < gPhobCount; i++) {
        gPhobArray[i]->PostRace();
    }
}

// Tears the race physics down (kPhysEndRequested): stops rumble, frees the cameras, impulse table and "PhysMessage"
// packet, deletes every phob and gPhobArray, then frees the race systems (corners, boost, popups, awards, deity, track
// mesh, phob list, replay and more), the util centerline and the updatables.
void CleanupRaceSession(void) {
    int i;
    StopAllRumble();
    PhysReplayUninstallEventHandler(HandlePhobPrintEvent);
    ClearWeatherEffects();
    CleanupCameraManager();
    FreeExternalImpulseTable();
    MemFreeType1(gPhysMessage);
    gPhysMessage = 0;
    for (i = 0; i < gPhobCount; i++) {
        delete gPhobArray[i];
    }
    delete[] gPhobArray;
    gPhobArray = 0;
    DestroyCornerPool();
    ReleaseSolGroups();
    ClearBoostManager();
    ClearPopupResources();
    ShutdownAwards();
    ShutdownActionSequences();
    UnloadMorphGroups();
    MutPhobEnd();
    SoEventEnd();
    PSysEnd();
    FreeJumpCams();
    FreeDeity();
    FreeTireList();
    OnRacePhysicsCleanup();
    FreeInterludeActionList();
    FreeRaceMusic();
    FreeGarageTweak();
    ShutdownCarBodyModule();
    FreeDamageInfo();
    FreeAlarmEvents();
    UnloadTrackMesh();
    UninstallCollisionSoundHandlers();
    FreePhobList();
    FreePhysReplay();
    delete gUtilCenterLine;
    gUtilCenterLine = 0;
    ClearReplayFlags();
    SetSoundListenerCount(1);
    EndUpdatables();
    gCarElemCount = 0;
    DeleteAllUpdatables();
}

// Installs the track objects' static collision table as the game collision group.
void PhysTaskSetSolGroup(SolGroup* group) { SetGameSolGroup(group); }

// Returns the body descriptor available to the factory and Init while physics constructs an object.
BodyDesc* GetCurrentPhobMsg(void) { return gCurrentPhobMsg; }

// Counts ticks since reset or pause before the screenshot override. Under 40 (0.67 s) the boost (horn) button is off.
s32 GetFramesSincePause(void) { return gFramesSincePause; }

// Would advance the packet serial to release an interlude effect wait. Shipped scripts omit that event.
void BumpPhysMessageSerial(void) { gPhysMessageSerial++; }

// Returns the physics packet serial for an interlude fade wait that the shipped scripts do not use.
s32 GetPhysMessageSerial(void) { return gPhysMessageSerial; }

// Puts the race back at its start (at the end of InitializeRacePhysics and from ApplyNextPhysicsMode): frame 0, new
// random seeds in a race (replay recording on) but the race's own in its replay, every phob and race system reset,
// cameras back on the player cars unless a replay plays, and gPhysMessageSerial bumped.
void ResetRacePhysics(void) {
    int i;
    gNextPhob = 0;
    gPhysicsTickAlpha = 1.0f;
    gCarSetupsPending = 0;
    gFramesSincePause = 0;
    ResetWorldMorphs();
    if (IsReplayRecording()) {
        MakeRandomSeeds(gRandomSeeds4);
        MakeRandomSeeds(gRandomSeeds3);
        MakeRandomSeeds(gRandomSeeds5);
    }
    Seeds();
    SetPhysicsFrame(0);
    ResetAllMorphGroups();
    ClearAlarmEvents();
    SavePopupSeenFlags();
    ResetMasterState();
    ResetCollisionSounds();
    ClearJumpCamStates();
    ResetTreeHits();
    ResetRaceAi();
    ResetDeity();
    ResetRecordManagers();
    EnableTrackCollision();
    for (i = 0; i < gPhobCount; i++) {
        gPhobArray[i]->Reset();
    }
    ResetDeityRace();
    ResetCameraManager();
    if (!IsReplayPlaying()) {
        for (i = 0; i < gPhysPlayerCount; i++) {
            SetCameraNextTarget(gPlayerCarIndices[i], i);
        }
    }
    for (i = 0; i < kWorldViewSlots; i++) {
        memset(&gPlayerButtonEvents[i], 0, sizeof(ViewMsg));
    }
    for (i = 0; i < kRaceCarSlots; i++) {
        gPhysMessageHistory[i].name[0] = 0;
    }
    NetworkResetRace();
    InitializeDamageSlots();
    if (!IsNetworkSessionActive()) {
        gPhysicsClock.Reset();
    }
    gPhysMessageSerial++;
    ActivateAiCars();
    ResetAwardsForRace();
    StopActionSequencesAndRumble();
    ResetInterlude();
    ResetRaceMusic();
    ResetLightning();
    ResetUpdatables();
    RestartPhysListeners();
}

// UpdatePhysicsState's running and post-race states call this: UpdatePhysicsTick once for each tick
// GetPhysicsTicksToRun gives.
void RunPhysicsTicks(void) {
    int n;
    int i;
    fn_802E4C18(1);
    n = GetPhysicsTicksToRun(&gPhysicsClock);
    for (i = 0; i < n; i++) {
        UpdatePhysicsTick();
    }
}

// Starts replay playback, locks race results and pauses awards if enabled.
void StartReplayAndPauseAwards(void) {
    StartReplayPlayback();
    LockRaceResults();
    PauseAwardsIfEnabled();
}

// Ends replay playback, resumes awards if enabled and unlocks race results.
void EndReplayAndResumeAwards(void) {
    EndReplayPlayback();
    ResumeAwards();
    UnlockRaceResults();
}

// Stores the car in slot i. For a player car, also maps the low two flag bits to that slot in gPlayerCarIndices.
void RegisterRaceCar(CarBody* race_car, int i) {
    gRaceCarRecs[i] = race_car;
    if (race_car->def.type == kCarPlayer) {
        gPlayerCarIndices[race_car->def.flags & 3] = i;
    }
}

// Returns the race car pointer below kRaceCarSlots and null at or above it. The index must be nonnegative.
CarBody* GetRaceCarRec(int i) {
    if (i < kRaceCarSlots) {
        return gRaceCarRecs[i];
    }
    return 0;
}

// Reads gPlayerCarIndices using slot zero for a negative index. No upper bound is checked.
s32 GetPlayerCarIndex(int i) {
    if (i < 0) {
        i = 0;
    }
    return gPlayerCarIndices[i];
}

// Returns the league player count saved at physics setup, independent of the current number of views.
s32 GetPhysPlayerCount(void) { return gPhysPlayerCount; }

// PhysicsAddMessage uses the registered type size to count message bytes.
// An unknown type calls GamePanic.
s32 GetMessageSizeOfType(u32 type) {
    PhobType* t = FindPhobType(type);
    if (t) {
        return t->size;
    }
    GamePanic("Can't find message size for type %s", FourCCToString(type));
    return -1;
}

// Reports the freeze flag, which stays clear because the physics tick copies a request that stays zero.
int IsPhysicsFrozen(void) { return gPhysFrozen; }

// Requests a change to the tutorial challenge list flag for the next physics tick to pick up.
void SetChalListOpenRequest(u8 requested) { gChalListOpenRequest = requested; }

// Returns the tutorial list state latched at tick start for player controls and big-jump sound.
int IsChalListOpen(void) { return gChalListOpen; }

// Appends a type byte and payload to this tick's messages if the resulting size stays below 4096 bytes.
void AppendPhysMsg(u8 type, const void* data, u32 n) { AppendMessageData(&gPhysMsgBuffer, type, data, n); }

// Queues a tagged event if the result stays below 4096 bytes. Packing copies and clears the event queue.
void AppendPhysEvent(u8 type, const void* data, u32 n) { AppendMessageData(&gPhysEventBuffer, type, data, n); }

// Three time converters nothing calls: the linker drops them, and their assert messages are all that is left in the
// game (the names are from those messages; what they computed is not known).
void ConvertPTimeToPhysicsTime(void) { GamePanic("ConvertPTimeToPhysicsTime: bad approximation"); }
// Unused tick-to-PTime stub. It calls GamePanic instead of converting the tick count.
void ConvertPhysicsTickToPTime(void) { GamePanic("ConvertPhysicsTickToPTime: bad approximation"); }
// Unused PTime-to-tick stub. It would stop the game without computing a tick count.
void ConvertPTimeToPhysicsTick(void) { GamePanic("ConvertPTimeToPhysicsTick: bad approximation"); }

// Converts whole ticks of clock error to seconds for a silent diagnostic just before the packet wait timeout panic.
f32 GetPhysicsTimeDeviation(void) { return (kFrameTime) * GetPhysicsTickDeviation(&gPhysicsClock); }

// Discards the text from the unused interlude debug and physics packet print events.
void PhobPrint(const char* fmt, ...) {}

// The off-road and impact warnings stay disabled. This empty print routine would display neither message.
void PhobPrintPlayer(s32 pad, const char* fmt, ...) {}

// Packs hi and lo into the upper and lower 16 bits of the player's event id and increments the event count.
void PostPlayerButtonEvent(int i, u32 hi, u32 lo) {
    gPlayerButtonEvents[i].id = (hi << 16) | (u16)lo;
    gPlayerButtonEvents[i].count++;
}

// Fills and returns the "PhysMessage" packet (see top): serial, view cars, numViews (1 in a replay, recording off, in
// a single-view camera mode or packet playback), each view's camera and button event, the time interpolated by
// gPhysicsTickAlpha, phob draw states, deity, damage, arena status, stats, morphs, msgs and events (events cleared).
StatePacket* PackPhysicsState(void) {
    StatePacket* p = gPhysMessage;
    u8* buf;
    int i;
    p->serial = gPhysMessageSerial;
    buf = p->phobs;
    p->numViews = gPlayerViewCount;
    for (i = 0; i < kWorldViewSlots; i++) {
        p->cams[i] = gPlayerCarIndices[i];
    }
    if (!IsReplayRecording() || IsSingleViewCameraMode(GetCameraMode(0)) || IsPhysicsPacketPlayback()) {
        p->numViews = 1;
    }
    gPhysViewCount = p->numViews;
    for (i = 0; i < gPlayerViewCount; i++) {
        CamView* c = &p->views[i];
        UpdateCameraTracking(c, i);
        c->button_event_id = gPlayerButtonEvents[i].id;
        c->button_event_count = gPlayerButtonEvents[i].count;
    }
    SetSoundListenerCount(gPhysViewCount);
    f32 now = gPhysicsTime;
    p->time = kFrameTime * (gPhysicsTickAlpha - 1.0f) + now;
    for (i = 0; i < gPhobCount; i++) {
        gPhobArray[i]->FillDrawState(buf);
    }
    FillDeityStatus(p);
    FillDamageInfo(p);
    FillArenaStatus(p);
    p->stats = gPhysStats;
    SetPlayerLightning(p);
    for (i = 0; i < 75; i++) {
        p->morph_weights[i] = gWorldMorphWeights[i];
    }
    p->msgs = gPhysMsgBuffer;
    p->events = gPhysEventBuffer;
    gPhysEventBuffer.size = 0;
    return p;
}

// Returns the start of the physics draw data so dashboard setup can locate each car's state by its offset.
u8* GetPhysMessagePhobs(void) { return gPhysMessage->phobs; }
