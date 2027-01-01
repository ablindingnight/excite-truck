// Runs the race simulation from loading through the finish and fades the picture between starts.
// At load time, objects describe their physical properties. The game builds the simulation, resets the
// trucks and cameras, then tells the race systems that the simulation has started.
// Before drawing the next view, the game updates the simulation and normally waits for the race clock
// to advance. In slow motion or on pause it can use the current positions without waiting for a new tick.
// Unused: taking a screenshot would also skip the wait. The game provides no controls for capture.
// Restart from the pause menu keeps the race mode. Unless already black, the picture starts fading
// out and the game requests a pause. Leaving the menu replaces that request with a request to resume.
// At black the game resets the race clock, trucks and cameras, asks to resume and fades back in.
// Retry from race results and a new race chosen after replay both start from black. Once replay
// playback ends, the simulation ignores requests to unpause while still in replay.
// The HOME Menu freezes a fade-in and prevents a fade-out from finishing.
// Talks to: world, animobj, phystask, gameloop, replay, recordmgr, mixer.
#include "game/aistub.h"
#include "game/interlude.h"
#include "game/phystask.h"
#include <string.h>
#include "game/common.h"
#include "game/pgfx.h"
#include "game/mixer.h"
#include "game/csreplay.h"
#include "game/recordmgr.h"
#include "game/physics.h"
#include "game/kernel.h"
#include "game/homebtn.h"
#include "game/gx.h"
#include "game/log.h"
#include "game/mathutil.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/statepacket.h"
#include "game/locstring.h"
#include "game/raceopts.h"
#include "game/physstate.h"
#include "game/physdriver.h"
#include "game/deity.h"
#include "game/vmem.h"
#include "game/weather.h"
#include "game/carbody.h"
#include "game/memstream.h"
#include "game/assoc.h"
#include "game/stub6.h"

struct RaceMode {
    // Sets mode to 4 and clears the flags and extra byte.
    void Clear(void) {
        mode = 4;
        flags = 0;
        memset(extra, 0, sizeof(extra));
    }
    // 4 (kPhysModeRestart) when cleared; in gNextPhysicsMode it means restart without changing the mode.
    s32 mode;     // offset 0x0
    u32 flags;    // offset 0x4
    // StartPhysicsMode's extra byte is copied here; never read.
    u8 extra[1];  // offset 0x8
};

struct PendingCall {
    // set is only ever cleared, so no controller swap is ever pending.
    u8 set;  // offset 0x0
    s32 a;   // offset 0x4
    s32 b;   // offset 0x8
    u8 pad[0x30 - 0xC];
};

// The screen fade of the physics state. state: 0 idle, 1 fading in, 2 fading out, 3 fully faded out. alpha runs 0 to
// 255; hold counts UpdateFadeState calls to stay at 255.
struct Fader {
    // Physics frame of the last fade step. FadeIn sets it 3 ahead, but the first step just overwrites it.
    s32 frame;          // offset 0x0
    // GetMilliseconds at the last paused fade step. FadeIn sets it 50 ahead; the first paused step overwrites it.
    s32 time;           // offset 0x4
    s32 hold;           // offset 0x8
    s32 state;          // offset 0xC
    // Called once when the fade finishes, then cleared; only FadeOut sets one.
    void (*done)(void);  // offset 0x10
    u8 alpha;           // offset 0x14
};

#include "game/physlistener.h"

u8 gPhysicsActive;
u8 gPhysicsPaused;
s32 gPhysicsPauseRequest;
s32 gPhysicsFrame;  // frame
f32 gPhysicsTime;  // time
s32 gPhysMessageSize;
f32 gPhysicsWaitTime;
u8 gRaceEndPending;
s32 lbl_8055E3D8;  // written, never read
MemBuffer* gPhysicsInitBuffer;
MemStream* gPhysicsInitStream;
u8 gPhysicsInitialized;
s32 gPostRaceMode;
u8 gPostRacePending;
VolumeHandle* gPhysicsVolumeHandle;
volatile s32 gPhysicsState;  // state
s32 gPhysicsSeed;
f32 gLastDriverUpdateTime;
s32 gPhysicsListenerCount;

volatile s32 gPhysicsSpeedMode = kPhysicsRealTime;
f32 gSlowMotionScale = 3.0f;

RaceMode gPhysicsMode;
RaceMode gNextPhysicsMode;
EventDesc gPhysicsRaceOpts;
char gPhysicsName[0x20];
PendingCall gPendingControllerSwap;
LocString gDnfText("High_Scores:DNF");
u8 lbl_80430454[0x104];  // unreferenced bytes after the DNF string (symbols.txt had them inside gDnfText)
Fader gPhysFader;
IRaceListener* gPhysicsListeners[8];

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

// Starts a race's physics: stores the options, name and seed, sets the state to kPhysOff and the paused flag, sets
// the clocks to frame 0, and opens the 0x10000 byte init stream that world objects write their messages into.
void BeginPhysicsInit(const RaceOpts* opts, const char* name, const s32* seed) {
    gPhysicsActive = 1;
    gPhysicsSeed = *seed;
    (RaceOpts&)gPhysicsRaceOpts = *opts;
    strcpy(gPhysicsName, name);
    gPhysicsState = kPhysOff;
    gPhysicsPaused = 1;
    gPhysicsPauseRequest = kPauseReqNone;
    gRaceEndPending = 0;
    gPostRacePending = 0;
    gPostRaceMode = 0;
    lbl_8055E3D8 = 1;
    gPhysicsSpeedMode = kPhysicsRealTime;
    gSlowMotionScale = 3.0f;
    SetPhysicsFrame(0);
    ClearWeatherLoaded();
    PhysTaskResetMorphs();
    gPhysicsMode.Clear();
    gNextPhysicsMode.Clear();
    gPhysicsMode.mode = 0;
    gPhysicsMode.flags = 0x2800;
    if (!(opts->flags & 1)) {
        gPhysicsMode.flags |= 0x400;
    }
    gPhysicsInitialized = 1;
    lbl_8055A3A0 = 1.0f;
    gPhysMessageSize = 0;
    gPhysicsInitBuffer = CreateMemBuffer(0x10000);
    gPhysicsInitStream = CreateMemStream(gPhysicsInitBuffer);
    ResetMemStreamPosition(gPhysicsInitStream);
    ResetPhysDrivers();
    OnPhysicsInit();
    InstallPgfxHandler();
    ResetAssocEntries();
    InitPhysListeners();
}

// Ends the listeners, frees the init stream and the physics drivers.
void ShutdownPhysics(void) {
    EndPhysListeners();
    gPhysicsState = kPhysOff;
    ShutdownAssocTable();
    UninstallPgfxHandler();
    OnPhysicsShutdown();
    FreePhysDrivers();
    DeleteMemStream(gPhysicsInitStream);
    DeleteMemoryBuffer(gPhysicsInitBuffer);
    InvalidateWeatherSettings();
    gPhysicsActive = 0;
}

// Runs one physics state update, which can process several ticks in the running state.
void PhysicsUpdate(void) { UpdatePhysicsState(); }

// Closes the init stream (-1 marks its end) and runs UpdatePhysicsState until the init is done (at most 10 tries),
// then starts running, fades in and starts the listeners.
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

// Asks for the end and runs UpdatePhysicsState until it has ended (at most 10 tries).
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

// Requests a restart of the race through a fade out and fade in (the fade out is
// skipped when already fully faded out).
void RestartPhysics(void) {
    if (IsPhysFaderActive()) {
        DebugPrint("physics: hey, phys-fader was active (restart)");
    }
    gNextPhysicsMode.mode = kPhysModeRestart;
    FadeToPhysicsRestart();
}

// Stripped from ET; only its strings remain.
void PrintPhysicsMode(int mode, u32 flags) {
    const char* modes[] = {"Long Intro", "Player-drives", "Pack-off-track", "Immediate"};
    const char* flagNames[] = {"", "Restart Weekend", "Interlude", "No Pause", "Fade From Black", "PRACTICE"};
}

// Request a race mode using the low byte. Read options from bits 8 through 16, ignoring 0x100 after
// setup. Use the first matching option in this order.
// With 0x1000 reset immediately without starting a fade. With 0x8000 fade out and replace the request
// to pause with one to resume, as when choosing a Tutorial challenge. With 0x10000 go straight to
// black. Otherwise request a pause and fade out. Skip a fade-out if the picture is already black.
// Except for the immediate reset, reset at black, ask to resume and fade in.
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

// Unused by the shipped interludes. Would resume physics during fade-out and signal the script before fading in.
void PhysicsFadeOutResume(void) { FadeOutAndResumePhysics(); }

// Enters the post-race state (unless arg is 3) and then runs the post-race setup; each wait is at most 10 tries.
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

// Starts a fresh fade-out to request race end in fader state 0 (clear) or 3 (opaque).
void FadeOutAndEndRaceIfIdle(void) {
    if (!IsPhysFaderActive()) {
        FadeOutAndEndRace();
    }
}

// Adds a message to the init stream; pos gets the message's offset (the running total of the message type sizes).
// data[0] is the type and data[1] its size in bytes.
void PhysicsAddMessage(s32* data, s32* pos) {
    s32 p = gPhysMessageSize;
    *pos = p;
    WriteValueToStream(gPhysicsInitStream, p);
    MemStreamWrite(gPhysicsInitStream, data, data[1]);
    gPhysMessageSize += GetMessageSizeOfType(data[0]);
}

// Returns the current simulation mode's flags. Setup starts with 0x2800, plus 0x400 unless the unused solo race option
// (1) is set.
// Runs but does nothing: when no lesson or event supplies a start, 0x400 gives player trucks temporary start mode 4,
// the same center line spot as mode 0 (placecar.cpp). 0x800 puts computer drivers to sleep on reset and has the unshown
// trackside camera measure from halfway around the course. Before the first simulation tick the game replaces these
// flags with 0x1200 and resets the race again, and neither 0x400 nor 0x800 returns.
s32 GetPhysicsFlags(void) { return gPhysicsMode.flags; }

// Returns the current physics mode number without its flags.
s32 GetPhysicsMode(void) { return gPhysicsMode.mode; }

// Rivals are off, so the null state pointer skips this read. The car fade would need mode 2, but the game sets 1.
s32 GetPostRaceMode(void) { return gPostRaceMode; }

// Returns the shared event description that physics filled from the race setup.
EventDesc* GetPhysicsRaceOpts(void) { return &gPhysicsRaceOpts; }

// Despite the name, this points to the car count saved at physics initialization.
s32* GetPhysicsSeed(void) { return &gPhysicsSeed; }

// Queues a pause for the physics tick to apply. A later resume request can replace it.
void PausePhysics(void) { gPhysicsPauseRequest = kPauseReqPause; }

// Requests resume and calls an empty AI hook. The task drops the request if a playing replay is finished.
void ResumePhysics(void) {
    gPhysicsPauseRequest = kPauseReqResume;
    OnAiPhysicsResumed();
}

// Reports the current physics pause, including the temporary pause for a screenshot.
int IsPhysicsPaused(void) { return gPhysicsPaused; }

// Stores the physics speed mode and sets gPhysicsTickAlpha to 1 only for real time.
void SetPhysicsSpeedMode(s32 mode) {
    gPhysicsSpeedMode = mode;
    if (gPhysicsSpeedMode == kPhysicsRealTime) {
        gPhysicsTickAlpha = 1.0f;
    }
}

// Returns the physics timing mode used by the tick clock and the state packet wait.
s32 GetPhysicsSpeedMode(void) { return gPhysicsSpeedMode; }

// The single-view crash orbit sets the scale to 3, its initial value, then selects slow motion separately.
void SetSlowMotionScale(f32 scale) { gSlowMotionScale = scale; }

// Returns the factor that stretches physics ticks and reduces the number of ticks per fade in slow motion.
f32 GetSlowMotionScale(void) { return gSlowMotionScale; }

// Sets the frame and the physics time (frame times 0.016683351).
void SetPhysicsFrame(s32 frame) {
    gPhysicsFrame = frame;
    gPhysicsTime = kFrameTime * frame;
}

// Advances the physics fade and runs its completion callback when the fade and hold have finished.
void PhysicsUpdateFade(void) { UpdateFadeState(); }

// Runs the physics once, and again until the frame changes (only once in slow motion, when paused or when taking a
// screenshot), panicking after 10 s. Blends 5 percent of the wait into gPhysicsWaitTime; the wait is timed only to
// the start of the last update, so it is 0 when the first update ends it. Then packs the state and the fade alpha.
StatePacket* PhysicsGetStatePacked(void) {
    s32 frame = gPhysicsFrame;
    s32 t0 = GetMilliseconds();
    int n = 0;
    s64 start = GetMicroseconds();
    s64 now = start;
    for (;;) {
        PhysicsUpdate();
        if (GetPhysicsSpeedMode() == kPhysicsSlowMotion || gPhysicsPaused || frame != gPhysicsFrame ||
            IsTakingScreenshot()) {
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
    f32 waitMs = 0.001f * (now - start);
    gPhysicsWaitTime = waitMs + 0.95f * (gPhysicsWaitTime - waitMs);
    StatePacket* pkt = PackPhysicsState();
    pkt->fade = UpdateFadeAlpha();
    ApplyInterludeFade(&pkt->fade);
    return pkt;
}

// Stripped from ET; only its strings remain.
void FormatRaceTimes(void) {
    const char* fmts[] = {"%s%s%01d:%02d%c%02d", "%s%02d%c%02d", "%s%s%01d:%02d%c%01d", "%s%02d%c%01d"};
}

// Advances gLastDriverUpdateTime. Its PhysDriverUpdate call (dt limited to 0.01 to 0.25 s) does nothing once physics
// has started; UpdatePhysDrivers (phystask) updates the drivers.
void UpdatePhysicsDeltaTime(void) {
    f32 t = gPhysicsTime;
    f32 dt = t - gLastDriverUpdateTime;
    dt = MinF(0.25f, dt);
    dt = MaxF(0.01f, dt);
    PhysDriverUpdate(dt);
    gLastDriverUpdateTime = t;
}

// Copies the size and that many payload bytes; PackPhysicsState copies the message and event queues with it.
EventQueue& EventQueue::operator=(const EventQueue& src) {
    size = src.size;
    memcpy(data, src.data, src.size);
    return *this;
}

// UpdatePhysicsState and ResetPhysicsForMode reset race physics and resume running.
// A restart skips the mode change.
void ApplyNextPhysicsMode(void) {
    if (gNextPhysicsMode.mode != kPhysModeRestart) {
        gPhysicsMode = gNextPhysicsMode;
        gNextPhysicsMode.Clear();
    }
    ResetRacePhysics();
    gPhysicsState = kPhysRunning;
}

// One step of the state machine: applies a queued controller swap (none is ever queued), then acts by gPhysicsState
// (init, run ticks, apply the next mode, post-race, end), then does any pending race end and post-race work.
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
        EnterPostRacePhysics();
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
        FinishRaceState();
        gRaceEndPending = 0;
    }
    if (gPostRacePending) {
        PostRacePhobs();
        gPostRacePending = 0;
    }
}

// Fade-out callback: marks the race for the physics state update to finish.
void request_race_end_after_fade(void) { gRaceEndPending = 1; }

// Start the fade-in at black. Measure the first running step from three simulation ticks after the
// fade starts and the first paused step from 50 milliseconds after the start. An early step can leave
// the picture black. Each step sets the next starting point for the clock it used, leaving the other
// clock alone.
static inline void FadeIn(void) {
    gPhysFader.state = 1;
    gPhysFader.done = 0;
    gPhysFader.time = GetMilliseconds() + 50;
    gPhysFader.frame = gPhysicsFrame + 3;
    gPhysFader.hold = 0;
    gPhysFader.alpha = 0;
}

// Starts the race fade-in from opaque, with the fader clock set 50 ms and three physics frames ahead.
void PhysicsFadeIn(void) { FadeIn(); }

// Bumps the physics message serial, resumes physics and starts fading in.
void ResumePhysicsAndFadeIn(void) {
    BumpPhysMessageSerial();
    ResumePhysics();
    FadeIn();
}

// Unless the next mode is a restart, unlocks the race results (locking them again when the next mode's flags have
// 0x200); sets the physics frame to 0 when not recording a replay; then applies the next mode.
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

// Applies the mode reset without a fade. The race reset zeroes the frame even during replay recording.
void PhysicsResetForMode(void) { ResetPhysicsForMode(); }

// Resets physics for the mode, resumes physics and starts fading in.
void RestartPhysicsAndFadeIn(void) {
    ResetPhysicsForMode();
    ResumePhysics();
    FadeIn();
}

// Reports a fade in progress. Both the clear and fully opaque resting states count as idle.
int IsPhysFaderActive(void) { return gPhysFader.state != 0 && gPhysFader.state != 3; }

// Starts a fade out that calls done when it finishes, and pauses the physics.
static inline void FadeOut(void (*done)(void)) {
    gPhysFader.done = done;
    gPhysFader.state = 2;
    gPhysFader.time = GetMilliseconds();
    gPhysFader.frame = gPhysicsFrame;
    gPhysFader.hold = 7;
    gPhysFader.alpha = 0;
    PausePhysics();
}

// StartPhysicsMode calls this to restart once the screen is opaque and then fade in.
void FadeAndRestartPhysics(void) {
    if (gPhysFader.state == 3) {
        RestartPhysicsAndFadeIn();
    } else {
        FadeOut(RestartPhysicsAndFadeIn);
    }
    ResumePhysics();
}

// Restarts physics and fades in immediately in state 3. Otherwise leaves that work to the fade-out callback.
void FadeToPhysicsRestart(void) {
    if (gPhysFader.state == 3) {
        RestartPhysicsAndFadeIn();
    } else {
        FadeOut(RestartPhysicsAndFadeIn);
    }
}

// Starts a fade that requests race end on completion. The immediate resume request replaces FadeOut's pause.
void FadeOutAndEndRace(void) {
    FadeOut(request_race_end_after_fade);
    ResumePhysics();
}

// Unused interlude fade. Requests resume now and again when the callback starts the fade-in.
void FadeOutAndResumePhysics(void) {
    FadeOut(ResumePhysicsAndFadeIn);
    ResumePhysics();
}

// Advance the fade in whole shades. With the simulation running, count up to two ticks per step toward
// a nominal 45 ticks at normal speed or 15 ticks at one-third speed. While paused, count up to 33 ms
// per step toward 750 ms. Discarding fractions at each step can stretch the fade.
// With the HOME Menu open, freeze a fade-in. During a fade-out, stop advancing, limit black to 250
// out of 255 and restart the seven-check wait. To finish fading out, seven simulation checks must
// find full black, including the first one that reaches it. Reading the shade for drawing also steps
// the fade but does not count toward the seven checks.
static inline void FadeStep(void) {
    if (gPhysFader.state == 1 || gPhysFader.state == 2) {
        if (IsHomeButtonActive()) {
            if (gPhysFader.state == 2) {
                int a = gPhysFader.alpha;
                gPhysFader.hold = 7;
                gPhysFader.alpha = MIN(a, 250);
            }
        } else if (!gPhysicsPaused) {
            f32 speed = GetPhysicsSpeedMode() == kPhysicsSlowMotion ? GetSlowMotionScale() : 1.0f;
            int frames;
            int d;
            int a;
            s32 now;
            speed = MaxF(speed, 0.001f);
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

// Steps the fade; at alpha 255 it counts down hold, then finishes: a fade in goes to state 0 and a fade out to
// state 3, and done is called if set.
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

// Steps the fade and returns the fade amount (255 = fully faded out); it also sets the physics volume to match.
int UpdateFadeAlpha(void) {
    u8 a;
    FadeStep();
    if (gPhysFader.state == 0 || gPhysFader.state == 1) {
        a = 255 - gPhysFader.alpha;
    } else {
        a = gPhysFader.alpha;
    }
    SetVolumeClamped(gPhysicsVolumeHandle, (255 - a) / 255.0f);
    return a;
}

// Sets fade alpha to 255 and state to 3. IsPhysFaderActive treats this opaque state as inactive.
void SetPhysFaderOpaque(void) {
    gPhysFader.alpha = 255;
    gPhysFader.state = 3;
}

// Would call Init on one listener, but the race registers its listeners after this pass.
void InitPhysListener(IRaceListener* listener) { listener->Init(); }

// Calls one race listener's Start method after the initial physics reset.
void StartPhysListener(IRaceListener* listener) { listener->Start(); }

// Calls one listener's Restart method on a physics reset, including the reset before Start.
void RestartPhysListener(IRaceListener* listener) { listener->Restart(); }

// Calls one listener's Step method before the unpaused tick advances the frame number.
void StepPhysicsListener(IRaceListener* listener) { listener->Step(); }

// Would call End on one listener, but the race has already removed its listeners by shutdown.
void EndPhysListener(IRaceListener* listener) { listener->End(); }

// Calls the supplied function on physics listeners in array order, checking the listener count before each call.
void InvokePhysicsListeners(void (*fn)(IRaceListener*)) {
    for (int i = 0; i < gPhysicsListenerCount; i++) {
        fn(gPhysicsListeners[i]);
    }
}

// Adds a race listener (at most 8, not checked); adding one twice is a fatal error.
void RegisterPhysicsListener(IRaceListener* listener) {
    int n = gPhysicsListenerCount;
    for (int i = 0; i < n; i++) {
        if (listener == gPhysicsListeners[i]) {
            GamePanic("Physics: tried to register a state listener that was already registered!");
            return;
        }
    }
    gPhysicsListeners[n] = listener;
    gPhysicsListenerCount++;
}

// Removes the listener from gPhysicsListeners, moving the later ones down a place; a listener that is not registered is
// a fatal error ("Physics: tried to unregister a state listener that was not registered!").
void UnregisterPhysicsListener(IRaceListener* listener) {
    int n = gPhysicsListenerCount;
    for (int i = 0; i < n; i++) {
        if (listener == gPhysicsListeners[i]) {
            gPhysicsListenerCount--;
            memmove(&gPhysicsListeners[i], &gPhysicsListeners[i] + 1,
                    (gPhysicsListenerCount - i) * sizeof(gPhysicsListeners[0]));
            return;
        }
    }
    GamePanic("Physics: tried to unregister a state listener that was not registered!");
}

// Walks the listener list for Init before the race has added any listeners.
void InitPhysListeners(void) { InvokePhysicsListeners(InitPhysListener); }

// Sends Start in registration order after physics starts running and the fade-in begins.
void StartPhysListeners(void) { InvokePhysicsListeners(StartPhysListener); }

// Sends Restart to the registered listeners on both the initial race reset and later mode resets.
void RestartPhysListeners(void) { InvokePhysicsListeners(RestartPhysListener); }

// Sends Step to the listeners on unpaused ticks while the frame number still names the current tick.
void NotifyPhysicsStep(void) { InvokePhysicsListeners(StepPhysicsListener); }

// Walks the listener list for End after race cleanup has emptied it.
void EndPhysListeners(void) { InvokePhysicsListeners(EndPhysListener); }

// Appends to the eight-slot listener list without a capacity check. Duplicate registration triggers a panic.
void AddPhysicsListener(IRaceListener* l) { RegisterPhysicsListener(l); }

// Removes a listener and shifts later entries down in order. A missing listener triggers a panic.
void RemovePhysicsListener(IRaceListener* listener) { UnregisterPhysicsListener(listener); }
