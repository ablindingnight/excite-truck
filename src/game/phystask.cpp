// Physics objects (0x80177814-0x80179D08): the "phob" list built from the track's init stream (cars, trailers,
// statics, balls, wheels, obstacles, panels, mutables by four-character type), the fixed-rate physics tick
// (tick scheduling against the hires clock, per-frame subsystem updates, force channels), the state packet
// sent to the renderer, the view->car map and the event message buffers. Names are guesses apart from the
// strings.
// Types include PCAR, ACAR, TRLR, STAT, BALL and OBST. UpdatePhysicsTick is the tick; PackPhysicsState
// builds the state packet each frame; AppendPhysEvent queues events for the world.
// Talks to: physics, carbody, deity, physcol, cammgr, physreplay, weather, interlude, amaster.
#include "game/common.h"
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
#include <math.h>
#include "game/cartypes.h"


BOOL OptProfile(void);  // cmdline.cpp

extern "C" {
void* memset(void* dst, int c, u32 n);
void* memcpy(void* dst, const void* src, u32 n);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
s32 GetMilliseconds(void);
s64 GetMicroseconds(void);
void BusyWaitMilliseconds(int ms);
void StopRumble(int i);
void SetHeightMorphWeight(int i, f32 v);
void SetHeightMorphSpeed(int i, f32 v);
int IsReplayPlaying(void);
int IsPlaybackFinished(void);
int fn_801B526C(void);
void SampleFenceRopes(void);
void StepCarBodies(void);
void UpdateUpdatables(void);
void fn_801B535C(void* list, int n);
void ProcessReplayData(void* list, int n);
void ApplyCarSetup(void* car);
void PhysicsUpdateFade(void);
void UpdateDebugCamera(int a);
int IsTakingScreenshot(void);
void fn_80265D84(void);
void ProcessGreenFlagActivation(void);
void UpdateJumpCams(void);
void UpdateDamageSlots(void);
void ReplayHeldEffects(void);
void UpdateMusicState(void);
void UpdatePopupPause(void);
void UpdateHeightDeforms(void);
void SetWorldMorphWeight(int i, f32 v);
void ProcessAlarmEvents(void);
int IsInterludePlaying(void);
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
void fn_801279D0(void);
void fn_80179D8C(void* p, s32 pos);
int PhysCollideCheckRay(const f32* a, const f32* b, f32* hit, f32* n, s32* tri, s32* x, void* list, int count, s32 g);
void fn_801B5318(void* p);
s32 MemStreamReadU32(s32 s, s32* pos);
s32 GetStreamPosition(s32 s);
void MemStreamMap(s32 s, void* dst, s32 n);
void SetMemoryStreamPosition(s32 s, s32 pos);
s32 CreateMemStream(s32 a);
void ResetMemStreamPosition(s32 s);
void DeleteMemStream(s32 s);
int fn_80278820(void);
int fn_802787FC(void);
s32 GetPhysicsSpeedMode(void);
f32 GetSlowMotionScale(void);
int fn_80265D64(void);
s64 __div2i(s64 a, s64 b);
void SetCameraNextTarget(int car, int view);
void SetCarSetupType(int car, s32 kind);
void ResetWorldMorphs(void);
void ClearUpdateList(void);
s32* GetPhysicsSeed(void);
void CreateCarManagers(void);
void InitializeCrashMode(void);
void InitializePathManager(void);
void InitUpdatables(void);
void KeepSystemAlive(void);
void InitReplayFlags(void);
void SeedRandomGenerator(int a, s32 b, s32 c);
int LeagueGetPlayerCount(void);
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
void InitDeity(EventDesc* d);  // deity.cpp
void ClearInterludeState(void);
void LoadGoalLineSound(void);
void InitializeSoundEffects(void);
void fn_801C1B9C(void);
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
void* MemAllocType1(const char* tag, s32 size);
void InitObstacleParticles(void);
void StoreCenterLineLength(void);
void InitInterlude(void);
void InitializeWeatherSounds(void);
void ActSeqResetAll(void);
void SetEventHandler(int type, s32 (*fn)(void*));
void ResetRacePhysics(void);
void fn_801B2C6C(void);
void EnablePhysicsReplay(void);
void StopAllRumble(void);
void PhysReplayUninstallEventHandler(s32 (*fn)(void*));
void ClearWeatherEffects(void);
void CleanupCameraManager(void);
void FreeExternalImpulseTable(void);
void MemFreeType1(void* p);
void DestroyCornerPool(void);
void ReleaseSolGroups(void);
void ClearBoostManager(void);
void ClearPopupResources(void);
void ShutdownAwards(void);
void ShutdownActionSequences(void);
void UnloadMorphGroups(void);
void fn_801D32DC(void);
void fn_801D2210(void);
void fn_801C1BA0(void);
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
int IsReplayRecording(void);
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
void LockRaceResults(void);
void PauseAwardsIfEnabled(void);
void EndReplayPlayback(void);
void ResumeAwards(void);
void UnlockRaceResults(void);
s32 GetCameraMode(int a);
void UpdateCameraTracking(void* car, int i);
void FillDeityStatus(void* p);
void FillDamageInfo(void* p);
void FillArenaStatus(void* p);
void SetPlayerLightning(void* p);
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

static inline void Swap(char& a, char& b) {
    char t = a;
    a = b;
    b = t;
}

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
    if (!fn_801B526C()) {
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
            RaceCarRec* r = GetRaceCarRec(i);
            if (r) {
                ApplyCarSetup(r);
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
    net = fn_801B526C();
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
    fn_801279D0();
    if (busy) {
        gPhysicsPaused = saved;
    }
}

RigidBody* CollVolume::GetRigidBody(void) { return 0; }

int fn_801781C0(s32 x) {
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

char* FourCCToString(u32 v) {
    static char text[5];  // the four characters and the terminator (the callers print it with %s)
    *(u32*)text = v;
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

Phob* CreatePhobOfType(PhobMsg* m, s32 pos) {
    Phob* p = 0;
    PhobType* t;
    gCurrentPhobMsg = m;
    t = FindPhobType(m->type);
    if (t) {
        if (t->create) {
            p = t->create();
            if (p) {
                fn_80179D8C(p, pos);
                p->Init(m);
            } else {
                GamePanic("Can't create phobtype %s", FourCCToString(m->type));
            }
        } else {
            GamePanic("Creating phobtype %s is forbidden", FourCCToString(m->type));
        }
    } else {
        GamePanic("Can't find phobtype %s", FourCCToString(m->type));
    }
    gCurrentPhobMsg = 0;
    return p;
}

int CheckRayActivePhobs(const f32* a, const f32* b, f32* hit, f32* n, s32* tri, s32* x, s32 g) {
    return PhysCollideCheckRay(a, b, hit, n, tri, x, gActivePhobs, gActivePhobCount, g);
}

static inline void Set3(f32* v, f32 x, f32 y, f32 z) {
    v[0] = x;
    v[1] = y;
    v[2] = z;
}

int GetGroundHeightAndNormal(const f32* pos, f32* outY, f32* outN, s32* outTri, s32 x) {
    f32 below[3];
    f32 hit[3];
    f32 n[3];
    s32 tri;
    s32 tmp;
    Set3(below, pos[0], pos[1] - 1000.0f, pos[2]);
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

int HandlePhobMessageType(PhobMsg* m) {
    int car = 0;
    u32 t = m->type;
    if (t == 'CAR ' || t == 'PCAR' || t == 'ACAR' || t == 'NCAR') {
        car = 1;
    }
    if (car) {
        return 0;
    }
    if (t == 'OBST' && m->f50 == 0x14) {
        return 2;
    }
    return 1;
}

int ReadNextPhob(s32 s, Phob** out, int pass) {
    s32 pos;
    PhobMsg* m = 0;
    s32 at;
    Phob* r;
    MemStreamReadU32(s, &pos);
    if (pos < 0) {
        return 0;
    }
    at = GetStreamPosition(s);
    MemStreamMap(s, &m, 8);
    SetMemoryStreamPosition(s, at);
    MemStreamMap(s, &m, m->size);
    if (pass == HandlePhobMessageType(m)) {
        r = CreatePhobOfType(m, pos);
    } else {
        r = 0;
    }
    *out = r;
    return 1;
}

void AppendMessageData(MsgBuf* b, u8 type, const void* data, u32 n) {
    if (n + b->len + 1 < 0x1000) {
        b->data[b->len] = type;
        memcpy(b->data + b->len + 1, data, n);
        b->len = n + b->len + 1;
    }
}

s64 GetPhysClockDeviation(PhysClock* c);

int GetPhysicsTicksToRun(PhysClock* c) {
    int n;
    int fixed;
    s32 mode;
    if (OptProfile()) {
        return 1;
    }
    if (fn_80278820()) {
        return 10;
    }
    if (fn_802787FC()) {
        return 1;
    }
    if (GetPhysicsSpeedMode() == 2) {
        f32 speed = GetSlowMotionScale();
        s64 now = GetMicroseconds();
        s32 d = (s32)(now - c->last);
        f32 tick;
        int ti;
        d = d > 0 ? d : 0;
        d = d < 50000 ? d : 50000;
        tick = 16683.0f * speed;
        c->last = now;
        ti = (int)(tick < 0.0f ? tick - 0.5f : 0.5f + tick);
        if (!gPhysicsPaused) {
            gPhysicsTickAlpha += (f32)d / (f32)(ti < 1 ? 1 : ti);
        }
        {
            f32 acc = gPhysicsTickAlpha;
            n = (int)acc;
            gPhysicsTickAlpha = acc - (f32)n;
        }
        c->resync = 1;
        return gPhysicsPaused ? 1 : n;
    }
    gPhysicsTickAlpha = 1.0f;
    {
        if (DbgFlag(0x600)) {
            c->resync = 1;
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
        if (c->resync) {
            c->frame = gPhysicsFrame;
            c->base = (GetMicroseconds() + 0x2000) & ~(s64)0x3FFF;
            c->resync = 0;
        } else {
            n = ((s32)GetPhysClockDeviation(c) + 8341) / 16683;
            if (fn_801B526C()) {
                if ((n < 0 ? -n : n) > 10) {
                    c->resync = 1;
                }
                n = n > 0 ? n : 0;
                n = n < 4 ? n : 4;
            } else if (fn_80265D64()) {
                if (n > 12) {
                    n = 12;
                }
            } else {
                if (n > 8) {
                    c->resync = 1;
                }
                if (n < -8) {
                    if (n < -16) {
                        DebugPrint("phystask: hey, I needed to do %d ticks. ", n);
                        DebugPrint("phystask: deviation is %I64d usec", GetPhysClockDeviation(c));
                        DebugPrint("phystask: tick->usec is %I64d usec",
                                    c->base + (s64)(gPhysicsFrame - c->frame) * 16683);
                        DebugPrint("phystask: hires time is %I64d usec", GetMicroseconds());
                    }
                    c->resync = 1;
                }
                n = n > 0 ? n : 0;
                n = n < 8 ? n : 8;
            }
        }
    } else {
        c->resync = 1;
    }
    return n;
}

s64 GetPhysClockDeviation(PhysClock* c) {
    s64 e = c->base + (s64)(gPhysicsFrame - c->frame) * 16683;
    return GetMicroseconds() - e;
}

s32 GetPhysicsTickDeviation(PhysClock* c) { return GetPhysClockDeviation(c) / 16683; }

void PhobPrint(const char* fmt, ...);

s32 HandlePhobPrintEvent(u16* m) {
    PhobPrint((const char*)(m + 2));
    return m[0] + 4;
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
    RaceCarRec* ra;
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
    ra = GetRaceCarRec(a);
    rb = GetRaceCarRec(b);
    ka = ra->f1F0;
    kb = rb->f1F0;
    ma = ra->type;
    mb = rb->type;
    xb = ((SpringCar*)rb)->ctl;
    xa = ((SpringCar*)ra)->ctl;
    ((SpringCar*)ra)->SetController(0);
    ((SpringCar*)rb)->SetController(0);
    ((SpringCar*)ra)->SetController(xb);
    ((SpringCar*)rb)->SetController(xa);
    ra->f1F0 = kb;
    rb->f1F0 = ka;
    ra->type = mb;
    rb->type = ma;
    SetCarSetupType(a, kb);
    SetCarSetupType(b, ka);
}

void SetWorldMorphWeight(int i, f32 v) {
    gWorldMorphWeights[i] = v;
    SetHeightMorphWeight(i, v);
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
    fn_801C1B9C();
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
    gPhysMessage = (StatePacket*)MemAllocType1("PhysMessage", gPhysMessageSize + 0x2EE8);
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

void fn_80179110(void) {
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
    fn_801D32DC();
    fn_801D2210();
    fn_801C1BA0();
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

void PhysTaskSetSolGroup(void* g) { SetGameSolGroup(g); }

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
    if (!fn_80265D64()) {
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

void RegisterRaceCar(RaceCarRec* r, int i) {
    gRaceCarRecs[i] = r;
    if (r->f1F0 == kCarPlayer) {
        gPlayerCarIndices[r->ident.b6C & 3] = i;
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

void SetChalListOpenRequest(u8 v) { gChalListOpenRequest = v; }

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

void fn_801797A8(const char* fmt, ...) {}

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
    if (!IsReplayRecording() || fn_801781C0(GetCameraMode(0)) || fn_801B526C()) {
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
        p->forces[i] = gWorldMorphWeights[i];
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

/* Helper name unproven: same as ball.cpp's LerpMtx */
static inline void LerpMtx(PlainValMatrix* out, const PlainValMatrix* a, const PlainValMatrix* b, f32 t) {
    f32* d = (f32*)out;
    const f32* x = (const f32*)a;
    const f32* y = (const f32*)b;
    for (int i = 0; i < 12; i++) {
        *d++ = Lerp(*x++, *y++, t);
    }
}

// CollVolume::FillDrawState, by its linker name (the class is named Phob here; port: CollVolume::FillDrawState). The blend is the
// same 12-float LerpMtx loop as Ball::FillDrawState (exact sibling); with it the old const-pointer crutch is gone.
void FillDrawState__10CollVolumeFPUc(Phob* v, u8* buf) {  // writes the draw state
    u8* o = buf + v->a8;
    PlainValMatrix* out = (PlainValMatrix*)o;
    if ((f32)__fabs(gPhysicsTickAlpha - 1.0f) <= __float_epsilon[0]) {
        *out = v->world;
    } else {
        PlainValMatrix t;
        LerpMtx(&t, &v->prev, &v->world, gPhysicsTickAlpha);
        *out = t;
    }
    ((PhobPose*)o)->hint = v->hint[0];
}

u8* GetPhysMessagePhobs(void) { return gPhysMessage->phobs; }

}  // extern "C"
