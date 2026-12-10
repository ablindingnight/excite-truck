// Physics/race state (0x80176460-0x80177814): the race-wide physics state machine (init stream, running,
// restart, post-race), the race mode requests with their screen fader, the frame clock and the physics
// state listeners. Names are guesses apart from the strings.
// States: init, idle, running, new mode, post-race, end. Main functions: BeginPhysicsInit /
// FinishPhysicsInit, PhysicsAddMessage (the init stream world objects bind through), RestartPhysics and
// PhysicsGetStatePacked, whose wait for the next tick paces the game in normal play.
// Talks to: phystask, animobj (binding), world, recordmgr, physdriver, mixer.
#include "game/common.h"
#include "game/mathutil.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/statepacket.h"
#include "game/locstring.h"
#include "game/raceopts.h"
#include "game/physstate.h"

extern "C" {
char* strcpy(char* dst, const char* src);
void* memset(void* dst, int c, u32 n);
void* memcpy(void* dst, const void* src, u32 n);
void* memmove(void* dst, const void* src, u32 n);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
void ClearWeatherLoaded(void);
void InvalidateWeatherSettings(void);
void PhysTaskResetMorphs(void);
s32 CreateMemBuffer(s32 size);
s32 CreateMemStream(s32);
void ResetMemStreamPosition(s32);
void DeleteMemoryBuffer(s32 s);
void DeleteMemStream(s32 s);
void WriteValueToStream(s32 s, s32 pos);
s32 GetStreamPosition(s32 s);
void MemStreamWrite(s32 s, void* data, s32 size);
void ResetPhysicsFlagsAndState(void);
void FreePhysDrivers(void);
void Stub6PhysInit(void);
void Stub6PhysShutdown(void);
void InstallPgfxHandler(void);
void UninstallPgfxHandler(void);
void ResetAssocEntries(void);
void ShutdownAssocTable(void);
s32 AllocateVolumeHandle(const char* name);
void FreeVolumeHandle(s32* h);
void SetVolumeClamped(s32 h, f32 v);
s32 GetMessageSizeOfType(s32 a);
void OnAiPhysicsResumed(void);
s32 GetMilliseconds(void);
s64 GetMicroseconds(void);
s32 IsTakingScreenshot(void);
void BusyWaitMilliseconds(int a);
f32 GetPhysicsTimeDeviation(void);
struct StatePacket* PackPhysicsState(void);
void ApplyInterludeFade(s32* p);
void PhysDriverUpdate(f32 dt);
void ResetRacePhysics(void);
void fn_802E4C14(int a);
void SwapCarControllers(s32 a, s32 b);
void InitializeRacePhysics(s32 s);
void RunPhysicsTicks(void);
void fn_80179110(void);
void CleanupRaceSession(void);
void fn_801B235C(void);
void PostRacePhobs(void);
void BumpPhysMessageSerial(void);
void UnlockRaceResults(void);
void LockRaceResults(void);
int IsReplayRecording(void);
int IsHomeButtonActive(void);
f32 __cvt_sll_flt(s64 v);
}

struct RaceMode {
    void Clear(void) {
        mode = 4;
        flags = 0;
        memset(extra, 0, sizeof(extra));
    }
    s32 mode;     // offset 0x0
    u32 flags;    // offset 0x4
    u8 extra[1];  // offset 0x8
};

struct PendingCall {
    u8 set;  // offset 0x0
    s32 a;   // offset 0x4
    s32 b;   // offset 0x8
    u8 pad[0x30 - 0xC];
};

struct Fader {
    s32 frame;          // offset 0x0
    s32 time;           // offset 0x4
    s32 hold;           // offset 0x8
    s32 state;          // offset 0xC
    void (*done)(void);  // offset 0x10
    u8 alpha;           // offset 0x14
};

class PhysListener {
public:
    virtual void Init(void);     // 0x8
    virtual void Start(void);    // 0xC
    virtual void Restart(void);  // 0x10
    virtual void Pause(void);    // 0x14
    virtual void End(void);      // 0x18
};

u8 gPhysicsActive;
u8 gPhysicsPaused;
s32 gPhysicsPauseRequest;
s32 gPhysicsFrame;  // frame
f32 gPhysicsTime;  // time
s32 gPhysMessageSize;
f32 gPhysicsWaitTime;
u8 gRaceEndPending;
s32 lbl_8055E3D8;
s32 gPhysicsInitBuffer;
s32 gPhysicsInitStream;
u8 gPhysicsInitialized;
s32 gPostRaceMode;
u8 gPostRacePending;
s32 gPhysicsVolumeHandle;
volatile s32 gPhysicsState;  // state
s32 gPhysicsSeed;
f32 gLastDriverUpdateTime;
s32 gPhysicsListenerCount;

volatile s32 gPhysicsSpeedMode = 1;
f32 gSlowMotionScale = 3.0f;

RaceMode gPhysicsMode;
RaceMode gNextPhysicsMode;
EventDesc gPhysicsRaceOpts;
char gPhysicsName[0x20];
PendingCall gPendingControllerSwap;
LocString gDnfText("High_Scores:DNF");
u8 lbl_80430454[0x104];  // unreferenced bytes after the DNF string (symbols.txt had them inside gDnfText)
Fader gPhysFader;
PhysListener* gPhysicsListeners[8];

extern f32 lbl_8055A3A0;
extern f32 gPhysicsTickAlpha;

extern "C" {

void PhysicsUpdate(void);
void SetPhysicsFrame(s32 frame);
void UpdatePhysicsState(void);
void PhysicsFadeIn(void);
int IsPhysFaderActive(void);
void PhysicsResetForMode(void);
void FadeAndRestartPhysics(void);
void SetPhysFaderOpaque(void);
void FadeToPhysicsRestart(void);
void FadeOutAndEndRace(void);
void FadeOutAndResumePhysics(void);
void UpdateFadeState(void);
int UpdateFadeAlpha(void);
void InitPhysListeners(void);
void StartPhysListeners(void);
void EndPhysListeners(void);
void PausePhysics(void);
void ResumePhysics(void);
s32 GetPhysicsSpeedMode(void);
f32 GetSlowMotionScale(void);

void BeginPhysicsInit(const RaceOpts* s, const char* name, const s32* seed) {
    gPhysicsActive = 1;
    gPhysicsSeed = *seed;
    (RaceOpts&)gPhysicsRaceOpts = *s;
    strcpy(gPhysicsName, name);
    gPhysicsState = kPhysOff;
    gPhysicsPaused = 1;
    gPhysicsPauseRequest = kPauseReqNone;
    gRaceEndPending = 0;
    gPostRacePending = 0;
    gPostRaceMode = 0;
    lbl_8055E3D8 = 1;
    gPhysicsSpeedMode = 1;
    gSlowMotionScale = 3.0f;
    SetPhysicsFrame(0);
    ClearWeatherLoaded();
    PhysTaskResetMorphs();
    gPhysicsMode.Clear();
    gNextPhysicsMode.Clear();
    gPhysicsMode.mode = 0;
    gPhysicsMode.flags = 0x2800;
    if (!(s->flags & 1)) {
        gPhysicsMode.flags |= 0x400;
    }
    gPhysicsInitialized = 1;
    lbl_8055A3A0 = 1.0f;
    gPhysMessageSize = 0;
    gPhysicsInitBuffer = CreateMemBuffer(0x10000);
    gPhysicsInitStream = CreateMemStream(gPhysicsInitBuffer);
    ResetMemStreamPosition(gPhysicsInitStream);
    ResetPhysicsFlagsAndState();
    Stub6PhysInit();
    InstallPgfxHandler();
    ResetAssocEntries();
    InitPhysListeners();
}

void ShutdownPhysics(void) {
    EndPhysListeners();
    gPhysicsState = kPhysOff;
    ShutdownAssocTable();
    UninstallPgfxHandler();
    Stub6PhysShutdown();
    FreePhysDrivers();
    DeleteMemStream(gPhysicsInitStream);
    DeleteMemoryBuffer(gPhysicsInitBuffer);
    InvalidateWeatherSettings();
    gPhysicsActive = 0;
}

void PhysicsUpdate(void) { UpdatePhysicsState(); }

void FinishPhysicsInit(void) {
    gPhysicsState = kPhysInitRequested;
    WriteValueToStream(gPhysicsInitStream, -1);
    DebugPrint("physics: using %d of %d for init stream", GetStreamPosition(gPhysicsInitStream), 0x10000);
    int tries = 0;
    while (gPhysicsState == kPhysInitRequested) {
        UpdatePhysicsState();
        if (++tries >= 10) {
            GamePanic("can't get physics out of init");
        }
    }
    gPhysicsState = kPhysRunning;
    PhysicsFadeIn();
    gPhysicsVolumeHandle = AllocateVolumeHandle("physics");
    StartPhysListeners();
}

void EndPhysics(void) {
    int tries = 0;
    gPhysicsState = kPhysEndRequested;
    while (gPhysicsState != kPhysEnded) {
        UpdatePhysicsState();
        if (++tries >= 10) {
            GamePanic("can't get physics to end");
        }
    }
    FreeVolumeHandle(&gPhysicsVolumeHandle);
}

void RestartPhysics(void) {
    if (IsPhysFaderActive()) {
        DebugPrint("physics: hey, phys-fader was active (restart)");
    }
    gNextPhysicsMode.mode = kPhysModeRestart;
    FadeToPhysicsRestart();
}

void PrintPhysicsMode(int mode, u32 flags) {
    const char* modes[] = {"Long Intro", "Player-drives", "Pack-off-track", "Immediate"};
    const char* flagNames[] = {"", "Restart Weekend", "Interlude", "No Pause", "Fade From Black", "PRACTICE"};
}

void StartPhysicsMode(int mode, const u8* extra) {
    u32 flags = (mode & 0x1FF00) & ~(gPhysicsInitialized ? 0x100 : 0);
    mode &= 0xFF;
    PrintPhysicsMode(mode, flags);
    if (IsPhysFaderActive()) {
        DebugPrint("physics: hey, phys-fader was active! (new race mode)");
    }
    gNextPhysicsMode.mode = mode;
    gNextPhysicsMode.flags = flags;
    if (extra) {
        gNextPhysicsMode.extra[0] = *extra;
    }
    if (flags & 0x1000) {
        PhysicsResetForMode();
    } else if (flags & 0x8000) {
        FadeAndRestartPhysics();
    } else if (flags & 0x10000) {
        SetPhysFaderOpaque();
        FadeToPhysicsRestart();
    } else {
        FadeToPhysicsRestart();
    }
}

void PhysicsFadeOutResume(void) { FadeOutAndResumePhysics(); }

void StartPostRacePhysics(int arg) {
    int tries;
    if (arg != 3) {
        PausePhysics();
        gPhysicsState = kPhysPostRaceStart;
        tries = 0;
        while (gPhysicsState == kPhysPostRaceStart) {
            UpdatePhysicsState();
            if (++tries >= 10) {
                GamePanic("can't get physics to restart");
            }
        }
    }
    gPostRaceMode = arg;
    gPostRacePending = 1;
    tries = 0;
    while (gPostRacePending) {
        UpdatePhysicsState();
        if (++tries >= 10) {
            GamePanic("can't get physics to postrace phobs");
        }
    }
}

void FadeOutAndEndRaceIfIdle(void) {
    if (!IsPhysFaderActive()) {
        FadeOutAndEndRace();
    }
}

void PhysicsAddMessage(s32* data, s32* pos) {
    s32 p = gPhysMessageSize;
    *pos = p;
    WriteValueToStream(gPhysicsInitStream, p);
    MemStreamWrite(gPhysicsInitStream, data, data[1]);
    gPhysMessageSize += GetMessageSizeOfType(data[0]);
}

s32 GetPhysicsFlags(void) { return gPhysicsMode.flags; }

s32 GetPhysicsMode(void) { return gPhysicsMode.mode; }

s32 GetPostRaceMode(void) { return gPostRaceMode; }

EventDesc* GetPhysicsRaceOpts(void) { return &gPhysicsRaceOpts; }

s32* GetPhysicsSeed(void) { return &gPhysicsSeed; }

void PausePhysics(void) { gPhysicsPauseRequest = kPauseReqPause; }

void ResumePhysics(void) {
    gPhysicsPauseRequest = kPauseReqResume;
    OnAiPhysicsResumed();
}

int IsPhysicsPaused(void) { return gPhysicsPaused; }

void SetPhysicsSpeedMode(s32 m) {
    gPhysicsSpeedMode = m;
    if (gPhysicsSpeedMode == 1) {
        gPhysicsTickAlpha = 1.0f;
    }
}

s32 GetPhysicsSpeedMode(void) { return gPhysicsSpeedMode; }

void SetSlowMotionScale(f32 v) { gSlowMotionScale = v; }

f32 GetSlowMotionScale(void) { return gSlowMotionScale; }

void SetPhysicsFrame(s32 frame) {
    gPhysicsFrame = frame;
    gPhysicsTime = 0.016683351f * (f32)frame;
}

void PhysicsUpdateFade(void) { UpdateFadeState(); }

StatePacket* PhysicsGetStatePacked(void) {
    s32 frame = gPhysicsFrame;
    s32 t0 = GetMilliseconds();
    int n = 0;
    s64 start = GetMicroseconds();
    s64 now = start;
    for (;;) {
        PhysicsUpdate();
        if (GetPhysicsSpeedMode() == 2 || gPhysicsPaused || frame != gPhysicsFrame || IsTakingScreenshot()) {
            break;
        }
        BusyWaitMilliseconds(0);
        if (GetMilliseconds() - t0 > 10000) {
            DebugPrint("PhysicsGetStatePacket(): detail: deviation %f seconds", GetPhysicsTimeDeviation());
            GamePanic("PhysicsGetStatePacket(): waited for more than %d seconds", 10);
        }
        if ((u16)++n == 0) {
            DebugPrint("PhysicsGetStatePacked: waiting...%d", n);
        }
        now = GetMicroseconds();
    }
    f32 dt = 0.001f * (f32)(now - start);
    gPhysicsWaitTime = dt + 0.95f * (gPhysicsWaitTime - dt);
    StatePacket* pkt = PackPhysicsState();
    pkt->fade = UpdateFadeAlpha();
    ApplyInterludeFade(&pkt->fade);
    return pkt;
}

void fn_80176BA8(void) {
    const char* fmts[] = {"%s%s%01d:%02d%c%02d", "%s%02d%c%02d", "%s%s%01d:%02d%c%01d", "%s%02d%c%01d"};
}

void UpdatePhysicsDeltaTime(void) {
    f32 t = gPhysicsTime;
    f32 dt = t - gLastDriverUpdateTime;
    dt = MIN(0.25f, dt);
    dt = MAX(0.01f, dt);
    PhysDriverUpdate(dt);
    gLastDriverUpdateTime = t;
}

s32* CopySizedBuffer(s32* dst, const s32* src) {
    *dst = *src;
    memcpy(dst + 1, src + 1, *src);
    return dst;
}

void ApplyNextPhysicsMode(void) {
    if (gNextPhysicsMode.mode != kPhysModeRestart) {
        gPhysicsMode = gNextPhysicsMode;
        gNextPhysicsMode.Clear();
    }
    ResetRacePhysics();
    gPhysicsState = kPhysRunning;
}

void UpdatePhysicsState(void) {
    fn_802E4C14(1);
    if (gPendingControllerSwap.set) {
        SwapCarControllers(gPendingControllerSwap.a, gPendingControllerSwap.b);
        gPendingControllerSwap.set = 0;
    }
    switch (gPhysicsState) {
    case kPhysInitRequested:
        InitializeRacePhysics(gPhysicsInitBuffer);
        gPhysicsState = kPhysInitDone;
        break;
    case kPhysInitDone:
        break;
    case kPhysRunning:
        RunPhysicsTicks();
        break;
    case kPhysApplyMode:
        ApplyNextPhysicsMode();
        break;
    case kPhysPostRaceStart:
        fn_80179110();
        RunPhysicsTicks();
        gPhysicsState = kPhysPostRace;
        break;
    case kPhysPostRace:
        RunPhysicsTicks();
        break;
    case kPhysEndRequested:
        CleanupRaceSession();
        gPhysicsState = kPhysEnded;
        break;
    case kPhysEnded:
        break;
    default:
        GamePanic("Unknown physics state: %d", gPhysicsState);
        break;
    }
    if (gRaceEndPending) {
        fn_801B235C();
        gRaceEndPending = 0;
    }
    if (gPostRacePending) {
        PostRacePhobs();
        gPostRacePending = 0;
    }
}

void fn_80176DD4(void) { gRaceEndPending = 1; }

static inline void FadeIn(void) {
    gPhysFader.state = 1;
    gPhysFader.done = 0;
    gPhysFader.time = GetMilliseconds() + 50;
    gPhysFader.frame = gPhysicsFrame + 3;
    gPhysFader.hold = 0;
    gPhysFader.alpha = 0;
}

void PhysicsFadeIn(void) { FadeIn(); }

void ResumePhysicsAndFadeIn(void) {
    BumpPhysMessageSerial();
    ResumePhysics();
    FadeIn();
}

void ResetPhysicsForMode(void) {
    if (gNextPhysicsMode.mode != kPhysModeRestart) {
        UnlockRaceResults();
        if (gNextPhysicsMode.flags & 0x200) {
            LockRaceResults();
        }
    }
    if (!IsReplayRecording()) {
        SetPhysicsFrame(0);
    }
    ApplyNextPhysicsMode();
}

void PhysicsResetForMode(void) { ResetPhysicsForMode(); }

void RestartPhysicsAndFadeIn(void) {
    ResetPhysicsForMode();
    ResumePhysics();
    FadeIn();
}

int IsPhysFaderActive(void) { return gPhysFader.state != 0 && gPhysFader.state != 3; }

static inline void FadeOut(void (*done)(void)) {
    gPhysFader.done = done;
    gPhysFader.state = 2;
    gPhysFader.time = GetMilliseconds();
    gPhysFader.frame = gPhysicsFrame;
    gPhysFader.hold = 7;
    gPhysFader.alpha = 0;
    PausePhysics();
}

void FadeAndRestartPhysics(void) {
    if (gPhysFader.state == 3) {
        RestartPhysicsAndFadeIn();
    } else {
        FadeOut(RestartPhysicsAndFadeIn);
    }
    ResumePhysics();
}

void FadeToPhysicsRestart(void) {
    if (gPhysFader.state == 3) {
        RestartPhysicsAndFadeIn();
    } else {
        FadeOut(RestartPhysicsAndFadeIn);
    }
}

void FadeOutAndEndRace(void) {
    FadeOut(fn_80176DD4);
    ResumePhysics();
}

void FadeOutAndResumePhysics(void) {
    FadeOut(ResumePhysicsAndFadeIn);
    ResumePhysics();
}

static inline void FadeStep(void) {
    if (gPhysFader.state == 1 || gPhysFader.state == 2) {
        if (IsHomeButtonActive()) {
            if (gPhysFader.state == 2) {
                int a = gPhysFader.alpha;
                gPhysFader.hold = 7;
                gPhysFader.alpha = MIN(a, 250);
            }
        } else if (!gPhysicsPaused) {
            f32 speed = GetPhysicsSpeedMode() == 2 ? GetSlowMotionScale() : 1.0f;
            int frames;
            int d;
            int a;
            s32 now;
            speed = MAX(speed, 0.001f);
            frames = (int)(45.0f / speed);
            now = gPhysicsFrame;
            d = MIN(2, now - gPhysFader.frame);
            a = ClampByte(gPhysFader.alpha + (d * 255) / frames);
            gPhysFader.frame = now;
            gPhysFader.alpha = a;
        } else {
            s32 t = GetMilliseconds();
            int d = MIN(33, t - gPhysFader.time);
            gPhysFader.alpha = ClampByte(gPhysFader.alpha + (d * 255) / 750);
            gPhysFader.time = t;
        }
    }
}

void UpdateFadeState(void) {
    FadeStep();
    if (gPhysFader.alpha == 255 && gPhysFader.hold > 0) {
        gPhysFader.hold--;
    }
    if (gPhysFader.alpha == 255 && gPhysFader.hold <= 0 && (gPhysFader.state == 1 || gPhysFader.state == 2)) {
        s32 ns = 3;
        if (gPhysFader.state == 1) {
            ns = 0;
        }
        gPhysFader.state = ns;
        if (gPhysFader.done) {
            gPhysFader.done();
            gPhysFader.done = 0;
        }
    }
}

int UpdateFadeAlpha(void) {
    u8 a;
    FadeStep();
    if (gPhysFader.state == 0 || gPhysFader.state == 1) {
        a = 255 - gPhysFader.alpha;
    } else {
        a = gPhysFader.alpha;
    }
    SetVolumeClamped(gPhysicsVolumeHandle, (f32)(255 - a) / 255.0f);
    return a;
}

void SetPhysFaderOpaque(void) {
    gPhysFader.alpha = 255;
    gPhysFader.state = 3;
}

void InitPhysListener(PhysListener* l) { l->Init(); }

void StartPhysListener(PhysListener* l) { l->Start(); }

void RestartPhysListener(PhysListener* l) { l->Restart(); }

void PausePhysicsListener(PhysListener* l) { l->Pause(); }

void EndPhysListener(PhysListener* l) { l->End(); }

void InvokePhysicsListeners(void (*fn)(PhysListener*)) {
    for (int i = 0; i < gPhysicsListenerCount; i++) {
        fn(gPhysicsListeners[i]);
    }
}

void RegisterPhysicsListener(PhysListener* l) {
    int n = gPhysicsListenerCount;
    for (int i = 0; i < n; i++) {
        if (l == gPhysicsListeners[i]) {
            GamePanic("Physics: tried to register a state listener that was already registered!");
            return;
        }
    }
    gPhysicsListeners[n] = l;
    gPhysicsListenerCount++;
}

void UnregisterPhysicsListener(PhysListener* l) {
    int n = gPhysicsListenerCount;
    for (int i = 0; i < n; i++) {
        if (l == gPhysicsListeners[i]) {
            gPhysicsListenerCount--;
            memmove(&gPhysicsListeners[i], &gPhysicsListeners[i] + 1, (gPhysicsListenerCount - i) * sizeof(gPhysicsListeners[0]));
            return;
        }
    }
    GamePanic("Physics: tried to unregister a state listener that was not registered!");
}

void InitPhysListeners(void) { InvokePhysicsListeners(InitPhysListener); }

void StartPhysListeners(void) { InvokePhysicsListeners(StartPhysListener); }

void RestartPhysListeners(void) { InvokePhysicsListeners(RestartPhysListener); }

void NotifyPhysicsPaused(void) { InvokePhysicsListeners(PausePhysicsListener); }

void EndPhysListeners(void) { InvokePhysicsListeners(EndPhysListener); }

void AddPhysicsListener(PhysListener* l) { RegisterPhysicsListener(l); }

void RemovePhysicsListener(PhysListener* l) { UnregisterPhysicsListener(l); }

}  // extern "C"
