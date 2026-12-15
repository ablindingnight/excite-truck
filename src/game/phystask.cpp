// Physics objects (0x80177814-0x80179D08): the "phob" list built from the track's init stream (cars, trailers,
// statics, balls, wheels, obstacles, panels, mutables by four-character type), the fixed-rate physics tick
// (tick scheduling against the hires clock, per-frame subsystem updates, force channels), the state packet
// sent to the renderer, the view->car map and the event message buffers. Names are guesses apart from the
// strings.
// Types include PCAR, ACAR, TRLR, STAT, BALL and OBST. UpdatePhysicsTick is the tick; PackPhysicsState
// builds the state packet each frame; AppendPhysEvent queues events for the world.
// Talks to: physics, carbody, deity, physcol, cammgr, physreplay, weather, interlude, amaster.
#include <string.h>
#include "game/common.h"
#include "game/vecmul.h"
#include "game/lerpmtx.h"
#include "game/physreplay.h"
#include "game/csreplay.h"
#include "game/interlude.h"
#include "game/recordmgr.h"
#include "game/league.h"
#include "game/cammgr.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/rjoy.h"
#include "game/unk_80127398.h"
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
#include "game/phob.h"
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



extern "C" {
void SetHeightMorphWeight(int i, f32 v);
void SetHeightMorphSpeed(int i, f32 v);
int IsPlaybackFinished(void);
void SampleFenceRopes(void);
void StepCarBodies(void);
void UpdateUpdatables(void);
void fn_801B535C(void* list, int n);
void ProcessReplayData(void* list, int n);
void ApplyCarSetup(void* car);
void PhysicsUpdateFade(void);
void UpdateDebugCamera(int a);
void fn_80265D84(void);
void ProcessGreenFlagActivation(void);
void UpdateJumpCams(void);
void UpdateDamageSlots(void);
void ReplayHeldEffects(void);
void UpdateMusicState(void);
void UpdatePopupPause(void);
void UpdateHeightDeforms(void);
void SetWorldMorphWeight(int i, f32 weight);
void ProcessAlarmEvents(void);
void UpdateArenaMaster(void);
void debug_event(void);
void UpdateActionSequencesAndRumble(void);
void UpdateAICarStates(void);
void UpdateProxer(void);
void UpdatePhysDrivers(f32 dt);
void CollidePhobs(void* list, int n);
void UpdateWeatherEffects(void);
void ProcessLapCrossings(void);
void fn_80265D88(void);
void NotifyPhysicsPaused(void);
void RestartPhysListeners(void);
void SetPhysicsFrame(s32 frame);
s32 ProfAdvancePhysicsTick(void);
void SetPhobStatePacketOffset(void* p, s32 offset);
int PhysCollideCheckRay(const f32* a, const f32* b, f32* hit, f32* n, s32* tri, s32* x, void* list, int count, int (*g)(s32));
void fn_801B5318(void* p);
void MemStreamReadU32(s32 stream, s32* out);
s32 GetStreamPosition(s32 stream);
void MemStreamMap(s32 stream, void* out, s32 bytes);
void SetMemoryStreamPosition(s32 stream, s32 pos);
s32 CreateMemStream(s32 buffer);
void ResetMemStreamPosition(s32 stream);
void DeleteMemStream(s32 stream);
int ShouldFastForwardScriptPhysics(void);
int UseScriptMovieTickRate(void);
s64 __div2i(s64 a, s64 b);
void SetCarSetupType(int car, s32 kind);
void ResetWorldMorphs(void);
void ClearUpdateList(void);
s32* GetPhysicsSeed(void);
void CreateCarManagers(void);
void InitializeCrashMode(void);
void InitializePathManager(void);
void InitUpdatables(void);
void InitReplayFlags(void);
void SeedRandomGenerator(int a, s32 b, s32 c);
void ResetPhysReplay(void);
void InitPhobList(void);
void InitializeCollisionSoundManager(void);
void LoadTrackMesh(void);
void InitializeTireList(void);
void fn_801B06C8(void);
void InitializeAlarmEvents(void);
void InitializeDamageInfo(void);
void InitCarBodyModule(void);
void LoadGarageValues(void);
void InitDeity(EventDesc* race_desc);  // deity.cpp
void ClearInterludeState(void);
void LoadGoalLineSound(void);
void InitializeSoundEffects(void);
void PSysBegin(void);
void LoadSoEvents(void);
void ClearMutPhobs(void);
void LoadMorphAndRegionData(void);
void InitializeRumbleSound(void);
void InitAwards(void);
void LoadPopupDefinitions(void);
void CreateBoostManager(void);
void LoadArenaMaster(void);
void FinishTrackObjects(void);
void LoadTrackSolution(void);
void InitializeCornerPool(void);
void CreateReplay(void);
void StartTrackCollision(void);
void AllocExternalImpulseTable(int n);
void InitializeCameraManager(int nViews);  // camera manager start-up; retail passes the view count, the callee ignores it
void InitObstacleParticles(void);
void StoreCenterLineLength(void);
void InitInterlude(void);
void InitializeWeatherSounds(void);
void ActSeqResetAll(void);
void SetEventHandler(int type, s32 (*handler)(void*));
void ResetRacePhysics(void);
void fn_801B2C6C(void);
void EnablePhysicsReplay(void);
void StopAllRumble(void);
void PhysReplayUninstallEventHandler(s32 (*handler)(void*));
void ClearWeatherEffects(void);
void CleanupCameraManager(void);
void FreeExternalImpulseTable(void);
void DestroyCornerPool(void);
void ReleaseSolGroups(void);
void ClearBoostManager(void);
void ClearPopupResources(void);
void ShutdownAwards(void);
void ShutdownActionSequences(void);
void UnloadMorphGroups(void);
void MutPhobEnd(void);
void SoEventEnd(void);
void PSysEnd(void);
void FreeJumpCams(void);
void FreeDeity(void);
void FreeTireList(void);
void fn_801B06CC(void);
void FreeInterludeActionList(void);
void FreeRaceMusic(void);
void FreeGarageTweak(void);
void ShutdownCarBodyModule(void);
void FreeDamageInfo(void);
void FreeAlarmEvents(void);
void UnloadTrackMesh(void);
void UninstallCollisionSoundHandlers(void);
void FreePhobList(void);
void FreePhysReplay(void);
void ClearReplayFlags(void);
void SetSoundListenerCount(int a);
void EndUpdatables(void);
void DeleteAllUpdatables(void);
void SetGameSolGroup(void*);  // Group* (physcol.cpp)
void ResetAllMorphGroups(void);
void ClearAlarmEvents(void);
void SavePopupSeenFlags(void);
void ResetMasterState(void);
void ResetCollisionSounds(void);
void ClearJumpCamStates(void);
void ResetTreeHits(void);
void ResetRaceAi(void);
void ResetDeity(void);
void ResetRecordManagers(void);
void EnableTrackCollision(void);
void ResetDeityRace(void);
void ResetCameraManager(void);
void fn_80265D60(void);
void InitializeDamageSlots(void);
void ActivateAiCars(void);
void ResetAwardsForRace(void);
void StopActionSequencesAndRumble(void);
void ResetInterlude(void);
void ResetRaceMusic(void);
void ResetLightning(void);
void ResetUpdatables(void);
void fn_802E4C18(int a);
void StartReplayPlayback(void);
void PauseAwardsIfEnabled(void);
void EndReplayPlayback(void);
void ResumeAwards(void);
s32 GetCameraMode(int a);
void UpdateCameraTracking(void* car, int i);
void FillDeityStatus(void* status);
void FillDamageInfo(void* race);
void FillArenaStatus(void* p);
void SetPlayerLightning(void* race);
void* CopySizedBuffer(void* dst, const void* src);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

extern s32 gPhysicsPauseRequest;
extern s32 gPhysicsFrame;  // frame
extern f32 gPhysicsTime;  // time
extern s32 gPhysMessageSize;
extern u8 gPhysicsPaused;
extern s32 gExternalImpulseCount;
extern s32 gCarElemCount;
extern f32 __float_epsilon[];  // FLT_EPSILON

// PMtx: common.h's PlainValMatrix.
struct PhobMsg {
    u32 type;  // offset 0x0
    s32 size;  // offset 0x4
    u8 pad8[0x50 - 0x8];
    s32 f50;  // offset 0x50
};

struct RPacket;
struct PhobCar {
    u8 pad0[0x1E4];
    s32 f1E4;  // offset 0x1E4
};

struct MsgBuf {
    s32 len;          // offset 0x0
    u8 data[0x1000];  // offset 0x4
};

struct PhysClock {
    PhysClock(void) { Reset(); }
    void Reset(void) {
        resync = 1;
        f10 = 0;
        last = 0;
    }
    s32 frame;   // offset 0x0
    s32 f4;      // offset 0x4
    s64 base;    // offset 0x8
    s32 f10;     // offset 0x10
    u8 resync;   // offset 0x14
    s64 last;    // offset 0x18
};

struct HistEntry {
    char name[0x100];  // offset 0x0
    f32 time;          // offset 0x100
    s32 f104;          // offset 0x104
};

struct ViewMsg {
    u32 id;     // offset 0x0
    s32 count;  // offset 0x4
};

struct PhobType {
    u32 type;               // offset 0x0
    s32 size;               // offset 0x4
    Phob* (*create)(void);  // offset 0x8
};

class CenterLine;

// The utility line follower (idealline.cpp, 0x68).
class IdealFollower {
public:
    IdealFollower(int withTimes, CenterLine* line);
    virtual ~IdealFollower(void);
    u8 pad4[0x64];
};

#include "game/netcar.h"

#include "game/phobstatic.h"

struct BodyDesc;

// A rigid body whose shape can be mutated at run time (mutphob.cpp).
class MutPhob : public RigidBody {
public:
    MutPhob(void) {}
    virtual ~MutPhob(void);
    u8 pad1EC[0x29C - 0x1EC];  // MutPhob's own fields (mutphob.cpp)
};

IdealFollower* gUtilCenterLine;
s32 gRandomSeeds4[2];
s32 gRandomSeeds3[2];
s32 gRandomSeeds5[2];
s32 gPhysPlayerCount;  // car count
Phob** gPhobArray;
s32 gPhobCount;
s32 gNextPhob;
s32 gPlayerViewCount;
s32 gPhysViewCount;
s32 gPhysMessageSerial;
u8 gCarSetupsPending;
StatePacket* gPhysMessage;
PhobMsg* gCurrentPhobMsg;
s32 gFramesSincePause;
u8 gPhysFreezeRequest;  // only ever cleared in source: never set on retail, so gPhysFrozen stays 0
u8 gPhysFrozen;
u8 gChalListOpenRequest;
u8 gChalListOpen;
f32 gPhysicsTickAlpha;
extern "C" {
void MakeRandomSeeds(s32* out) {
    static s32 seed;
    s32 t = GetMilliseconds();
    out[0] = (seed + t) % 30000;
    seed += 0x9947;
    t = GetMilliseconds();
    out[1] = (seed + t) % 30000;
    seed += 0x2F1CD;
}
}

s32 gActivePhobCount;

s32 gWorldMorphTestIndex = -1;

s32 gPlayerCarIndices[4];  // view -> car
ViewMsg gPlayerButtonEvents[4];
PhysStats gPhysStats;
f32 gWorldMorphWeights[75];
f32 gPrevWorldMorphWeights[76];
RaceCarRec* gRaceCarRecs[8];
PhysClock gPhysicsClock;
MsgBuf gPhysMsgBuffer;
struct MsgBuf2 {
    s32 len;          // offset 0x0
    u8 data[0x1000];  // offset 0x4
    s32 f1004;        // offset 0x1004
};

MsgBuf gPhysEventBuffer;
MsgBuf2 gPhysicsTickMessageBuffer;
HistEntry gPhysMessageHistory[8];
Phob* gActivePhobs[0x200];

extern "C" {



void CollectActivePhobs(void) {
    int i;
    gActivePhobCount = 0;
    for (i = 0; i < gPhobCount; i++) {
        Phob* p = gPhobArray[i];
        if (p->IsActive() && p->IsRigidBody()) {
            gActivePhobs[gActivePhobCount++] = p;
        }
    }
}

int CollVolume::IsRigidBody(void) { return 0; }

int CollVolume::IsActive(void) { return 1; }

void ResetWorldMorphs(void) {
    int i;
    for (i = 0; i < 75; i++) {
        gPrevWorldMorphWeights[i] = 0.0f;
        gWorldMorphWeights[i] = 0.0f;
        SetHeightMorphWeight(i, 0.0f);
        SetHeightMorphSpeed(i, 0.0f);
    }
}

void StopAllRumble(void) {
    int i;
    for (i = 0; i < 4; i++) {
        StopRumble(i);
    }
}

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

void NormalizeNextPhob(void) {
    Phob* p;
    if (gNextPhob >= gPhobCount) {
        gNextPhob = 0;
    }
    p = gPhobArray[gNextPhob];
    if (p && p->IsRigidBody()) {
        PVec3 z;
        PVec3 y;
        PVec3 x;
        x.Set(p->mtx.basis.x.x, p->mtx.basis.x.y, p->mtx.basis.x.z);
        z.Set(p->mtx.basis.z.x, p->mtx.basis.z.y, p->mtx.basis.z.z);
        PSVECCrossProduct(&z, &x, &y);
        PSVECNormalize(&x, &x);
        PSVECNormalize(&y, &y);
        PSVECCrossProduct(&x, &y, &z);
        p->mtx.basis.x = x;
        p->mtx.basis.y = y;
        p->mtx.basis.z = z;
    }
    gNextPhob++;
}

void UpdatePhobs(void) {
    int i;
    if (!IsPhysicsPacketPlayback()) {
        SampleFenceRopes();
        StepCarBodies();
        UpdateUpdatables();
        for (i = 0; i < gActivePhobCount; i++) {
            gActivePhobs[i]->Update();
        }
        fn_801B535C(gPhobArray, gPhobCount);
    } else {
        ProcessReplayData(gPhobArray, gPhobCount);
    }
    for (i = 0; i < gActivePhobCount; i++) {
        gActivePhobs[i]->PostUpdate();
    }
}

RaceCarRec* GetRaceCarRec(int i);

void ApplyPendingCarSetups(void) {
    if (gCarSetupsPending) {
        int i;
        for (i = 0; i < 8; i++) {
            RaceCarRec* race_car = GetRaceCarRec(i);
            if (race_car) {
                ApplyCarSetup(race_car);
            }
        }
        gCarSetupsPending = 0;
    }
}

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
    gPhysMsgBuffer.len = 0;
    fn_80265D84();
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
    if (net || !paused) {
        for (int i = 0; i < 75; i++) {
            SetHeightMorphSpeed(i, 59.94f * (gWorldMorphWeights[i] - gPrevWorldMorphWeights[i]));
            gPrevWorldMorphWeights[i] = gWorldMorphWeights[i];
        }
        s32 k = gWorldMorphTestIndex;
        if (k >= 0 && k < 75) {
            f32 now = gPhysicsTime;
            f32 sn = sin(6.2831855f * (0.25f * now));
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
        gPhysicsTickMessageBuffer.len = 0;
        ApplyPendingCarSetups();
        UpdatePhysDrivers(0.016683351f);
        CollectActivePhobs();
        if (!net) {
            CollidePhobs(gActivePhobs, gActivePhobCount);
        }
        UpdatePhobs();
        for (int i = 0; i < gPhobCount; i++) {
            PhobCar* c = gPhobArray[i]->GetRigidBody();
            if (c) {
                c->f1E4 = 0;
            }
        }
        gExternalImpulseCount = 0;
        UpdateWeatherEffects();
    } else {
        UpdatePhysDrivers(0.016683351f);
    }
    ProcessLapCrossings();
    fn_80265D88();
    if (!paused) {
        NotifyPhysicsPaused();
        SetPhysicsFrame(gPhysicsFrame + 1);
    }
    ProfAdvancePhysicsTick();
    if (busy) {
        gPhysicsPaused = saved;
    }
}

RigidBody* CollVolume::GetRigidBody(void) { return 0; }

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

char* FourCCToString(u32 type) {
    static char text[5];  // the four characters and the terminator (the callers print it with %s)
    *(u32*)text = type;
    Swap(text[0], text[3]);
    Swap(text[1], text[2]);
    return text;
}

Phob* CreateNetCarInstance(void) { return (Phob*)new ("NetCar") NetCar; }

Phob* CreatePhobStatic(void) { return (Phob*)new ("PhobStatic") PhobStatic; }

Phob* CreateWheelPhob(void) { return (Phob*)new ("WheelPhob") Wheel; }

Phob* CreateMutablePhob(void) { return (Phob*)new ("MutablePhob") MutPhob; }

Phob* BuildLocalPlayerCar(void);
Phob* CreateAICar(void);
Phob* CreateTrailer(void);
Phob* CreateBall(void);
Phob* CreateTrackObstacle(void);
Phob* CreatePanelVolume(void);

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

PhobType* FindPhobType(u32 type) {
    PhobType* t;
    for (t = gPhobTypes; t->type; t++) {
        if (t->type == type) {
            return t;
        }
    }
    return 0;
}

Phob* CreatePhobOfType(PhobMsg* message, s32 pos) {
    Phob* p = 0;
    PhobType* t;
    gCurrentPhobMsg = message;
    t = FindPhobType(message->type);
    if (t) {
        if (t->create) {
            p = t->create();
            if (p) {
                SetPhobStatePacketOffset(p, pos);
                p->Init(message);
            } else {
                GamePanic("Can't create phobtype %s", FourCCToString(message->type));
            }
        } else {
            GamePanic("Creating phobtype %s is forbidden", FourCCToString(message->type));
        }
    } else {
        GamePanic("Can't find phobtype %s", FourCCToString(message->type));
    }
    gCurrentPhobMsg = 0;
    return p;
}

int CheckRayActivePhobs(const f32* a, const f32* b, f32* hit, f32* n, s32* tri, s32* x, int (*g)(s32)) {
    return PhysCollideCheckRay(a, b, hit, n, tri, x, gActivePhobs, gActivePhobCount, g);
}

int GetGroundHeightAndNormal(const f32* pos, f32* outY, f32* outN, s32* outTri, int (*x)(s32)) {
    f32 below[3];
    f32 hit[3];
    f32 n[3];
    s32 tri;
    s32 tmp;
    SetVec(below, pos[0], pos[1] - 1000.0f, pos[2]);
    if (CheckRayActivePhobs(pos, below, hit, n, &tri, &tmp, x)) {
        *outY = hit[1];
        if (outN) {
            outN[0] = n[0];
            outN[1] = n[1];
            outN[2] = n[2];
        }
        if (outTri) {
            *outTri = tri;
        }
        return 1;
    }
    return 0;
}

void AddPhob(Phob* p) {
    gPhobArray[gPhobCount++] = p;
    if (p->IsRigidBody()) {
        fn_801B5318(p);
    }
}

int HandlePhobMessageType(PhobMsg* message) {
    int car = 0;
    u32 t = message->type;
    if (t == 'CAR ' || t == 'PCAR' || t == 'ACAR' || t == 'NCAR') {
        car = 1;
    }
    if (car) {
        return 0;
    }
    if (t == 'OBST' && message->f50 == 0x14) {
        return 2;
    }
    return 1;
}

int ReadNextPhob(s32 stream, Phob** out, int pass) {
    s32 pos;
    PhobMsg* m = 0;
    s32 at;
    Phob* r;
    MemStreamReadU32(stream, &pos);
    if (pos < 0) {
        return 0;
    }
    at = GetStreamPosition(stream);
    MemStreamMap(stream, &m, 8);
    SetMemoryStreamPosition(stream, at);
    MemStreamMap(stream, &m, m->size);
    if (pass == HandlePhobMessageType(m)) {
        r = CreatePhobOfType(m, pos);
    } else {
        r = 0;
    }
    *out = r;
    return 1;
}

void AppendMessageData(MsgBuf* message_buf, u8 type, const void* data, u32 bytes) {
    if (bytes + message_buf->len + 1 < 0x1000) {
        message_buf->data[message_buf->len] = type;
        memcpy(message_buf->data + message_buf->len + 1, data, bytes);
        message_buf->len = bytes + message_buf->len + 1;
    }
}

s64 GetPhysClockDeviation(PhysClock* clock);

int GetPhysicsTicksToRun(PhysClock* clock) {
    int n;
    int fixed;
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
    if (GetPhysicsSpeedMode() == 2) {
        f32 speed = GetSlowMotionScale();
        s64 now = GetMicroseconds();
        s32 d = (s32)(now - clock->last);
        f32 tick;
        int ti;
        d = d > 0 ? d : 0;
        d = d < 50000 ? d : 50000;
        tick = 16683.0f * speed;
        clock->last = now;
        ti = (int)(tick < 0.0f ? tick - 0.5f : 0.5f + tick);
        if (!gPhysicsPaused) {
            gPhysicsTickAlpha += (f32)d / (f32)(ti < 1 ? 1 : ti);
        }
        {
            f32 acc = gPhysicsTickAlpha;
            n = (int)acc;
            gPhysicsTickAlpha = acc - (f32)n;
        }
        clock->resync = 1;
        return gPhysicsPaused ? 1 : n;
    }
    gPhysicsTickAlpha = 1.0f;
    {
        if (DbgFlag(0x600)) {
            clock->resync = 1;
            return 3;
        }
    }
    n = 1;
    mode = GetPhysicsSpeedMode();
    fixed = 1;
    if (!gPhysicsPaused && mode == 1) {
        fixed = 0;
    }
    if (mode == 0) {
        s32 f = gPhysicsFrame;
        n = 10;
        if ((u8)f < 0x80 && (u8)(f - 10) > 0x80) {
            BusyWaitMilliseconds(20);
        }
    }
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
                n = n > 0 ? n : 0;
                n = n < 4 ? n : 4;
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
                n = n > 0 ? n : 0;
                n = n < 8 ? n : 8;
            }
        }
    } else {
        clock->resync = 1;
    }
    return n;
}

s64 GetPhysClockDeviation(PhysClock* clock) {
    s64 e = clock->base + (s64)(gPhysicsFrame - clock->frame) * 16683;
    return GetMicroseconds() - e;
}

s32 GetPhysicsTickDeviation(PhysClock* clock) { return GetPhysClockDeviation(clock) / 16683; }

void PhobPrint(const char* fmt, ...);

s32 HandlePhobPrintEvent(u16* message) {
    PhobPrint((const char*)(message + 2));
    return message[0] + 4;
}

// CollShape::DrawDebug (slot 0x4C of the sphcoll shape tables), by its linker name. Empty in retail; the dead debug
// format string below is all that is left of its body (it was labelled PhysTaskDumpCars after that string).
static char kPhysTaskDumpCarsFormat[] = "PhysTaskDumpCars: %2d - (%3.2f, %3.2f, %3.2f) tri %d";
extern "C" void DrawDebug__9CollShapeFv(void) {}

void CollVolume::Notify(const RVec3* v, const RVec3* at, int kind, void* c, void* by) {}  // empty; in every collision vtable

PhysStats* GetPhysStats(void) { return &gPhysStats; }

IdealFollower* GetUtilCenterline(void) { return gUtilCenterLine; }

s32 GetPhysViewCount(void) { return gPhysViewCount; }

void SwapCarControllers(int a, int b) {
    s32 ma;
    s32 mb;
    Controller* xa;
    int i;
    Controller* xb;
    s32* slot;
    RaceCarRec* race_car;
    RaceCarRec* rb;
    s32 ka;
    s32 kb;
    slot = gPlayerCarIndices;
    for (i = 0; i < 4; i++, slot++) {
        if (a == *slot) {
            *slot = b;
            SetCameraNextTarget(b, i);
        } else if (b == *slot) {
            *slot = a;
            SetCameraNextTarget(a, i);
        }
    }
    race_car = GetRaceCarRec(a);
    rb = GetRaceCarRec(b);
    ka = race_car->car_type;
    kb = rb->car_type;
    ma = race_car->type;
    mb = rb->type;
    xb = ((SpringCar*)rb)->ctl;
    xa = ((SpringCar*)race_car)->ctl;
    ((SpringCar*)race_car)->SetController(0);
    ((SpringCar*)rb)->SetController(0);
    ((SpringCar*)race_car)->SetController(xb);
    ((SpringCar*)rb)->SetController(xa);
    race_car->car_type = kb;
    rb->car_type = ka;
    race_car->type = mb;
    rb->type = ma;
    SetCarSetupType(a, kb);
    SetCarSetupType(b, ka);
}

void SetWorldMorphWeight(int i, f32 weight) {
    gWorldMorphWeights[i] = weight;
    SetHeightMorphWeight(i, weight);
}

void PhysTaskResetMorphs(void) { ResetWorldMorphs(); }

static inline void Seeds(void) {
    SeedRandomGenerator(4, gRandomSeeds4[0], gRandomSeeds4[1]);
    SeedRandomGenerator(3, gRandomSeeds3[0], gRandomSeeds3[1]);
    SeedRandomGenerator(5, gRandomSeeds5[0], gRandomSeeds5[1]);
}

void InitializeRacePhysics(s32 stream) {
    int i;
    s32 s;
    int pass;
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
    for (i = 0; i < 4; i++) {
        gPlayerCarIndices[i] = -1;
        memset(&gPlayerButtonEvents[i], 0, sizeof(ViewMsg));
    }
    gPhysPlayerCount = LeagueGetPlayerCount();
    gNextPhob = 0;
    KeepSystemAlive();
    ResetPhysReplay();
    InitPhobList();
    InitializeCollisionSoundManager();
    LoadTrackMesh();
    InitializeTireList();
    fn_801B06C8();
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
    gPhobArray = new ("phob_list") Phob*[0x200];
    LoadTrackSolution();
    for (i = 0; i < 8; i++) {
        gRaceCarRecs[i] = 0;
    }
    gChalListOpenRequest = 0;
    gChalListOpen = 0;
    gPhysFreezeRequest = 0;
    gPhysFrozen = 0;
    gPhobCount = 0;
    gPhysicsTickMessageBuffer.len = 0;
    gPhysMsgBuffer.len = 0;
    gPhysEventBuffer.len = 0;
    s = CreateMemStream(stream);
    InitializeCornerPool();
    KeepSystemAlive();
    for (pass = 0; pass < 3; pass++) {
        Phob* p;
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
    gPhysViewCount = gPlayerViewCount = n > 1 ? n : 1;
    InitializeCameraManager(gPhysViewCount);
    gPhysMessage = (StatePacket*)MemAlloc("PhysMessage", gPhysMessageSize + 0x2EE8);
    InitObstacleParticles();
    KeepSystemAlive();
    StoreCenterLineLength();
    InitInterlude();
    gPhysicsClock.Reset();
    InitializeWeatherSounds();
    ActSeqResetAll();
    SetEventHandler(9, (s32 (*)(void*))HandlePhobPrintEvent);
    Seeds();
    KeepSystemAlive();
    ResetRacePhysics();
}

void EnterPostRacePhysics(void) {
    fn_801B2C6C();
    EnablePhysicsReplay();
    gPhysMessageSerial++;
}

void PostRacePhobs(void) {
    int i;
    for (i = 0; i < gPhobCount; i++) {
        gPhobArray[i]->PostRace();
    }
}

void CollVolume::PostRace(void) {}  // empty; in every collision vtable

void CleanupRaceSession(void) {
    int i;
    StopAllRumble();
    PhysReplayUninstallEventHandler((s32 (*)(void*))HandlePhobPrintEvent);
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
    fn_801B06CC();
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

void PhysTaskSetSolGroup(void* group) { SetGameSolGroup(group); }

PhobMsg* GetCurrentPhobMsg(void) { return gCurrentPhobMsg; }

s32 GetFramesSincePause(void) { return gFramesSincePause; }

void BumpPhysMessageSerial(void) { gPhysMessageSerial++; }

s32 GetPhysMessageSerial(void) { return gPhysMessageSerial; }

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
    for (i = 0; i < 4; i++) {
        memset(&gPlayerButtonEvents[i], 0, sizeof(ViewMsg));
    }
    for (i = 0; i < 8; i++) {
        gPhysMessageHistory[i].name[0] = 0;
    }
    fn_80265D60();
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

void RunPhysicsTicks(void) {
    int n;
    int i;
    fn_802E4C18(1);
    n = GetPhysicsTicksToRun(&gPhysicsClock);
    for (i = 0; i < n; i++) {
        UpdatePhysicsTick();
    }
}

void StartReplayAndPauseAwards(void) {
    StartReplayPlayback();
    LockRaceResults();
    PauseAwardsIfEnabled();
}

void EndReplayAndResumeAwards(void) {
    EndReplayPlayback();
    ResumeAwards();
    UnlockRaceResults();
}

void RegisterRaceCar(RaceCarRec* race_car, int i) {
    gRaceCarRecs[i] = race_car;
    if (race_car->car_type == kCarPlayer) {
        gPlayerCarIndices[race_car->ident.b6C & 3] = i;
    }
}

RaceCarRec* GetRaceCarRec(int i) {
    if (i < 8) {
        return gRaceCarRecs[i];
    }
    return 0;
}

s32 GetPlayerCarIndex(int i) {
    if (i < 0) {
        i = 0;
    }
    return gPlayerCarIndices[i];
}

s32 GetPhysPlayerCount(void) { return gPhysPlayerCount; }

s32 GetMessageSizeOfType(u32 type) {
    PhobType* t = FindPhobType(type);
    if (t) {
        return t->size;
    }
    GamePanic("Can't find message size for type %s", FourCCToString(type));
    return -1;
}

int IsPhysicsFrozen(void) { return gPhysFrozen; }

void SetChalListOpenRequest(u8 requested) { gChalListOpenRequest = requested; }

int IsChalListOpen(void) { return gChalListOpen; }

void AppendPhysMsg(u8 type, const void* data, u32 n) { AppendMessageData(&gPhysMsgBuffer, type, data, n); }

void AppendPhysEvent(u8 type, const void* data, u32 n) { AppendMessageData(&gPhysEventBuffer, type, data, n); }

// Three time converters nothing calls any more: the linker drops them, and their assert messages are all that
// is left in retail (the names are from those messages; what they computed is not known).
void ConvertPTimeToPhysicsTime(void) { GamePanic("ConvertPTimeToPhysicsTime: bad approximation"); }
void ConvertPhysicsTickToPTime(void) { GamePanic("ConvertPhysicsTickToPTime: bad approximation"); }
void ConvertPTimeToPhysicsTick(void) { GamePanic("ConvertPTimeToPhysicsTick: bad approximation"); }

f32 GetPhysicsTimeDeviation(void) { return 0.016683351f * (f32)GetPhysicsTickDeviation(&gPhysicsClock); }

void PhobPrint(const char* fmt, ...) {}

void PhobPrintPlayer(s32 pad, const char* fmt, ...) {}

void PostPlayerButtonEvent(int i, u32 hi, u32 lo) {
    gPlayerButtonEvents[i].id = (hi << 16) | (u16)lo;
    gPlayerButtonEvents[i].count++;
}

StatePacket* PackPhysicsState(void) {
    StatePacket* p = gPhysMessage;
    u8* buf;
    int i;
    p->serial = gPhysMessageSerial;
    buf = p->phobs;
    p->nViews = gPlayerViewCount;
    for (i = 0; i < 4; i++) {
        p->views[i] = gPlayerCarIndices[i];
    }
    if (!IsReplayRecording() || IsSingleViewCameraMode(GetCameraMode(0)) || IsPhysicsPacketPlayback()) {
        p->nViews = 1;
    }
    gPhysViewCount = p->nViews;
    for (i = 0; i < gPlayerViewCount; i++) {
        CarStateOut* c = &p->cars[i];
        UpdateCameraTracking(c, i);
        c->id = gPlayerButtonEvents[i].id;
        c->count = gPlayerButtonEvents[i].count;
    }
    SetSoundListenerCount(gPhysViewCount);
    f32 now = gPhysicsTime;
    p->time = 0.016683351f * (gPhysicsTickAlpha - 1.0f) + now;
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
    CopySizedBuffer(p->msgs, &gPhysMsgBuffer);
    CopySizedBuffer(p->events, &gPhysEventBuffer);
    gPhysEventBuffer.len = 0;
    return p;
}

// A volume's draw state in the frame buffer (CollVolume::FillDrawState writes it). Name unproven.
struct PhobPose {
    PlainValMatrix mtx;  // offset 0x0
    s16 hint;            // offset 0x30
};

// CollVolume::FillDrawState, by its linker name (the class is named Phob here; port: CollVolume::FillDrawState). The blend is the
// same 12-float LerpMtx loop as Ball::FillDrawState (exact sibling); with it the old const-pointer crutch is gone.
void FillDrawState__10CollVolumeFPUc(Phob* phob, u8* buf) {  // writes the draw state
    u8* draw_state = buf + phob->a8;
    PlainValMatrix* out = (PlainValMatrix*)draw_state;
    InterpolateDrawPose(*out, phob->prev, phob->world, gPhysicsTickAlpha);
    ((PhobPose*)draw_state)->hint = phob->hint[0];
}

u8* GetPhysMessagePhobs(void) { return gPhysMessage->phobs; }

}  // extern "C"
