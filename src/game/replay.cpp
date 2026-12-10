// Replay viewer (0x80008390-0x80009DC8): the playback loop with its key/action handling, the
// on-screen prompt legend (replaylyt.val), camera switching and the "debug replay" A/B-point and
// movie tool. Names come from the "Replay:" / "replay:" strings; function names are guesses.
// Replays re-run the physics (RestartPhysics) on the recorded input (playcar's Recorder).
// Talks to: gameloop (caller), physics, playcar, world, cscript, blimpcam.
#include <stdio.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/ilayout.h"
#include "game/locstring.h"
#include "game/raceopts.h"
#include "game/joy.h"
#include "macros.h"

template <class T, int N>
class FixedArray {
public:
    FixedArray(void) {
        data = storage;
        max = N;
        count = 0;
    }
    ~FixedArray(void) {
        data = NULL;
        count = 0;
        max = 0;
    }
    void Clear(void) { count = 0; }
    void Add(T x) { *Alloc() = x; }
    T* Alloc(void) { return &data[count++]; }
    int Has(T x) {
        int i;

        for (i = 0; i < count; i++) {
            if (x == data[i]) {
                return 1;
            }
        }
        return 0;
    }

    T* data;     // offset 0x0
    s32 count;   // offset 0x4
    s32 max;     // offset 0x8
    T storage[N];  // offset 0xC
};

#include "game/layoutoffset.h"
#include "game/clamp01.h"
#include "game/joydir.h"
#include "game/keycode.h"

extern "C" {
extern s32 gScreenWidth;  // screen width
extern s32 gScreenHeight;  // screen height
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
int SafeSprintf(char* buf, u32 size, const char* fmt, ...);
const char* GetLocalizedString(const char* key);
void DrawLayoutTextF(ILayout* layout, const char* name, const char* fmt, ...);
u32 GetBlimpCamFlags(void);
void SetBlimpCamFlags(u32 flags);
int IsPhysicsPaused(void);
void FlushDashDrawing(void);
int IsHomeButtonActive(void);
int ReadJoyStatus(JoyStatus* pad, int unk);
void SetPhysicsSpeedMode(int unk);
void SetForceCameraMovie(int unk);
void PausePhysics(void);
void ResumePhysics(void);
void RestartPhysics(void);
void StartRecordingOnTick(void);
void ClearSoundPrimaryOnly(void);
void SetPrimaryOnlyFlag(void);
void UpdateWorld(void);
void BeginRenderFrame(void);
void FinishRenderFrame(void);
void SetRenderViewport(int x, int y, int w, int h);
void DrawWorld(int a, int b);
void ResetTransformMatrix(PlainValMatrix* cam);
void SetRenderCamera(PlainValMatrix* cam);
void SetupCameraProjection(f32 a, f32 b, f32 c);
void GetScriptMovieRange(f32* a, f32* b);
f32 GetWorldTime(void);
int IsScriptMovieRunning(void);
void FormatAndPrintText(f32 scale, u32 color, int flags, f32 x, f32 y, const char* fmt, ...);
int IsScriptRecording(void);
void UpdateUIFrameTime(void);
void UpdateMenuJoyPads(void);
void FinishVideoFrame(void);
int IsKeyWaiting(void);
u32 ReadKey(void);
void SetScriptMovieStart(f32 t);
void SetMovieEndFrame(f32 t);
void CancelScriptMovie(void);
void EndRecordingOnTick(void);
void StartMovieRecording(const char* name);
void SetCameraNextMode(int cam, int a, int b);
void SetFreezeRequested(int unk);
void QueueNextViewTarget(int unk);
void QueuePrevViewTarget(int unk);
void SetDebugCameraMode(int cam);
int GetBlimpCamMode(void);
void SetReplayRecording(int unk);
int LeagueGetPlayerCount(void);
int GetPlayerController(int player);
void SetInputChannel(int pad);
int GetViewTargetCar(int player);
void SetViewTargetCar(int index, int unk);
ILayout* LoadOverlayLayout(const char* name);
int GetMilliseconds(void);
void StartReplayAndPauseAwards(void);
void EndReplayAndResumeAwards(void);
int HasEarnedGrade(void);
void fn_801E7E04(int a, int b);
int IsPlaybackFinished(void);
int GetLastKeyChannel(void);
int FindDriverIndex(int unk);
int GetWorldFadeAlpha(void);
void UpdateUIPulse(int unk);
void FadeOutAndEndRaceIfIdle(void);
void SelectNextViewCar(int unk);
void fn_801E882C(void);
void PlayNextSound(void);
void DrawLetterboxBars(int unk);
void FillScreen(u32 color);
}
int GetNumPlayers(void);
void DrawFade2(f32 t);
void ResetOverlaysForReplay(void);
void DrawReplayResultsMenu(int selection);
void DrawReplayOverlay(int unk);

struct ActionPrompt {
    s32 action;         // offset 0x0
    const char* glyph;  // offset 0x4
    const char* label;  // offset 0x8
};


struct PromptTimes {
    u8 visible;  // offset 0x0
    s32 SinceShown(s32 now) const { return now - shown; }
    s32 shown;   // offset 0x4
    s32 touched; // offset 0x8
};

struct ReplayClock {
    void Start(void) {
        last = GetMilliseconds();
        time = 0;
    }
    s32 last;  // offset 0x0
    s32 time;  // offset 0x4
};

// The action list lives in a wrapper object; its implicit dtor is the one registered.
struct ActionList {
    FixedArray<s32, 28> list;
};
ActionList gReplayActionList;
PromptTimes gReplayPromptTimes;

u8 lbl_8055D36C;
u8 gReplayScreenActive;  // replay running
s32 gReplayAdvancedActions;
ILayout* gReplayLayout;
bool gReplayRequests[2];  // restart / replay requested
u8 gReplayResultsUp;     // results menu up
ReplayClock gReplayClock;


bool gReplayAdvancedOverlay = 1;  // advanced overlay

void BuildReplayActions(void) {
    static const s32 multi[] = {0xF};
    static const s32 basic[] = {0x1, 0x15, 0x14, 0x13};
    static const s32 advanced[] = {0x1, 0x15, 0x14, 0x13, 0x10};
    // The D-pad actions are stored with the remaining replay action IDs.
    static const struct {
        s32 dir[4];
        s32 other[14];
    } navigation = {
        {0x2, 0x3, 0x4, 0x5},
        {0xE, 7, 8, 9, 0xA, 0xB, 0xC, 0xD, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B},
    };

    gReplayActionList.list.Clear();
    if (GetNumPlayers() > 1) {
        for (s32 i = 0; i < sizeof(multi) / sizeof(multi[0]); i++) {
            gReplayActionList.list.Add(multi[i]);
        }
    }
    if (!gReplayAdvancedActions) {
        for (s32 i = 0; i < sizeof(basic) / sizeof(basic[0]); i++) {
            gReplayActionList.list.Add(basic[i]);
        }
    } else {
        for (s32 i = 0; i < sizeof(advanced) / sizeof(advanced[0]); i++) {
            gReplayActionList.list.Add(advanced[i]);
        }
    }
    for (int j = 0; j < gReplayActionList.list.count; j++) {
        if (gReplayActionList.list.data[j] == 1) {
            for (s32 i = 0; i < sizeof(navigation.dir) / sizeof(navigation.dir[0]); i++) {
                gReplayActionList.list.Add(navigation.dir[i]);
            }
            break;
        }
    }
}

int IsReplayActionAllowed(s32 action) { return gReplayActionList.list.Has(action); }

void ToggleBlimpCamFlag(u32 bit) {
    u32 flags = GetBlimpCamFlags();
    SetBlimpCamFlags(flags & bit ? flags & ~bit : flags | bit);
}

int IsMirrorMode(void) { return (GetWorldRaceOpts()->flags >> 1) & 1; }


ActionPrompt gReplayPrompts[7] = {
    {0x1, "\\dpad", NULL},
    {0xF, "\\minus", NULL},
    {0x15, "\\plus", NULL},
    {0x14, "\\A", NULL},
    {0x13, "\\2", NULL},
    {0x10, "\\1", NULL},
    {0x11, "\\1", NULL},
};
void DrawReplayPrompts(int camera) {
    // The prompt being listed and its action.
    struct PromptIter {  /* Helper name unproven */
        s32 action;
        ActionPrompt* prompt;
        PromptIter() : action(0), prompt(0) {}
    } it;

    f32 t;
    f32 x;
    int n;
    u32 i;
    char name[64];
    char label[64];

    if (gReplayLayout) {
        int now = gReplayClock.time;
        int dt = now - gReplayPromptTimes.shown;
        if (dt < 600) {
            t = dt / 600.0f;
            t = Clamp01(t);
        } else {
            t = 1.0f;
        }
        if (now - gReplayPromptTimes.touched < 3000) {
            t = 1.0f - t;
        }
        x = 400.0f * t;
        f32 y = 0.0f;
        static LocString s_cameras("Replay:CAMERAS");
        static LocString s_changeCar("Replay:CHANGE_CAR");
        static LocString s_pause("Replay:PAUSE");
        static LocString s_restart("Replay:RESTART");
        static LocString s_exit("Replay:EXIT");
        static LocString s_basic("Replay:BASIC_OVERLAY");
        static LocString s_advanced("Replay:ADVANCED_OVERLAY");
        static LocString s_pauseTitle("Replay:PAUSE_TITLE");
        static LocString s_playTitle("Replay:PLAY_TITLE");
        static struct LabelInit {
            LabelInit(void) {
                gReplayPrompts[0].label = s_cameras.Get();
                gReplayPrompts[1].label = s_changeCar.Get();
                gReplayPrompts[2].label = s_pause.Get();
                gReplayPrompts[3].label = s_restart.Get();
                gReplayPrompts[4].label = s_exit.Get();
                gReplayPrompts[5].label = s_basic.Get();
                gReplayPrompts[6].label = s_advanced.Get();
            }
        } s_init;
        {
            LayoutOffset off(x, y);
            n = 0;
            for (i = 0, it.prompt = gReplayPrompts; i < 7; i++, it.prompt++) {
                it.action = it.prompt->action;
                for (int j = 0; j < gReplayActionList.list.count; j++) {
                    if (it.action == gReplayActionList.list.data[j]) {
                        SafeSprintf(name, sizeof(name), "prompt%d", n);
                        SafeSprintf(label, sizeof(label), "label%d", n);
                        if (gReplayLayout) {
                            DrawLayoutTextF(gReplayLayout, name, "%s", it.prompt->glyph);
                            DrawLayoutTextF(gReplayLayout, label, "%s", it.prompt->label);
                        }
                        n++;
                    }
                }
            }
        }
        if (IsPhysicsPaused()) {
            if (gReplayClock.time % 1000 < 500) {
                DrawLayoutTextF(gReplayLayout, "title", "%s", s_pauseTitle.Get());
            }
        } else {
            DrawLayoutTextF(gReplayLayout, "title", "%s", s_playTitle.Get());
        }
        if (camera != 4) {
            if (camera == 13 && IsMirrorMode()) {
                camera = 12;
            } else if (camera == 12 && IsMirrorMode()) {
                camera = 13;
            }
            switch (camera) {
            case 13:
                DrawLayoutTextF(gReplayLayout, "camera_type", "%s", GetLocalizedString("Replay:CAMERA_RIGHT"));
                break;
            case 12:
                DrawLayoutTextF(gReplayLayout, "camera_type", "%s", GetLocalizedString("Replay:CAMERA_LEFT"));
                break;
            case 14:
                DrawLayoutTextF(gReplayLayout, "camera_type", "%s", GetLocalizedString("Replay:CAMERA_UP"));
                break;
            case 7:
                DrawLayoutTextF(gReplayLayout, "camera_type", "%s", GetLocalizedString("Replay:CAMERA_DOWN"));
                break;
            default:
                DrawLayoutTextF(gReplayLayout, "camera_type", "%s", GetLocalizedString("Replay:CAMERA_DEFAULT"));
                break;
            }
        }
        FlushDashDrawing();
    }
}

// The localized prompt guards precede these counters in the small-data section.
f32 gReplayCameraModeTime;
s32 gReplayMovieCount;

enum { CAM_LEFT = 12, CAM_RIGHT = 13 };

int GetReplayCameraInput(void) {
    static s32 camMode = 4;
    int prev = camMode;
    JoyStatus pad;

    if (!gReplayResultsUp && !IsHomeButtonActive() && ReadJoyStatus(&pad, 0)) {
        u32 dir = pad.dir;
        if (dir == kJoyLeft) {
            camMode = IsMirrorMode() ? CAM_RIGHT : CAM_LEFT;
        } else if (dir == kJoyRight) {
            camMode = IsMirrorMode() ? CAM_LEFT : CAM_RIGHT;
        } else if (dir == kJoyDown) {
            camMode = 7;
        } else if (dir == kJoyUp) {
            camMode = 14;
        }
        int any = 0;
        if (pad.dir - 1 <= 7 && ((1 << (pad.dir - 1)) & 0x8B)) {
            any = 1;
        }
        if (!any && gReplayCameraModeTime > 1.0f && camMode != 4) {
            camMode = 4;
        }
        if (camMode != prev && (gReplayCameraModeTime > 1.0f || prev == 4)) {
            gReplayCameraModeTime = 0.0f;
        } else {
            camMode = prev;
        }
        gReplayCameraModeTime += 0.016683351f;
    }
    return camMode;
}

int ReplayKeyToAction(int key) {
    switch (key) {
    case kKeyLeft:
        return 2;
    case kKeyUp:
        return 4;
    case kKeyDown:
        return 5;
    case kKeyRight:
        return 3;
    case '\r':
        return 0x13;
    case ' ':
        return 0xF;
    case 'o':
        return 0xE;
    case kKeyPause:
        return 0x15;
    case kKeyPageUp:
        return 0x14;
    case kKeyEscape:
        return 0x12;
    case kKeyPageDown:
        return 0x15;
    case kKeyF1:
        return 0;
    case kKeyF2:
        return 0;
    case kKeyF3:
        return 0;
    case kKeyF4:
        return 0;
    case kKeyF5:
        return 0;
    case kKeyF6:
        return 0;
    case kKeyF7:
        return 0;
    case '1':
        return 0x17;
    case '2':
        return 0x18;
    case '0':
        return 0x19;
    case '-':
        return 0x1A;
    case '+':
        return 0x1B;
    }
    return 0;
}

int fn_80008F68(int action) {
    switch (action) {
    case 2:
    case 3:
    case 4:
    case 5:
    case 0x15:
        return 1;
    }
    return 0;
}

// Not referenced in the final game; kept for their strings.
static void DrawContinuePrompt(void) { DebugPrint("Press START to continue"); }

static void WarnDiverged(void) { DebugPrint("Replay has diverged!"); }

void RunDebugReplay(void) {
    char name[80];
    PlainValMatrix cam;

    DebugPrint("debug replay!");
    SetPhysicsSpeedMode(1);
    SetForceCameraMovie(1);
    int done = 0;
    PausePhysics();
    RestartPhysics();
    StartRecordingOnTick();
    u32 paused = IsPhysicsPaused() == 0;
    int resume = 0;
    while (!done) {
        u32 p = IsPhysicsPaused();
        if (p != paused) {
            paused = p;
            if (!p) {
                ClearSoundPrimaryOnly();
            } else {
                SetPrimaryOnlyFlag();
            }
        }
        UpdateWorld();
        BeginRenderFrame();
        SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
        DrawWorld(1, 0);
        SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
        ResetTransformMatrix(&cam);
        SetRenderCamera(&cam);
        SetupCameraProjection(1.0f, 1000.0f, DegToRad(82.5f));
        f32 a = 0.0f;
        f32 b = 0.0f;
        GetScriptMovieRange(&a, &b);
        f32 t = GetWorldTime();
        int inRange = 0;
        if (t >= a && t <= b) {
            inRange = 1;
        }
        if (!IsScriptMovieRunning() || !inRange) {
            f32 x = 0.5f * gScreenWidth - 20.0f;
            f32 y = 0.5f * gScreenHeight - 20.0f;
            FormatAndPrintText(1.0f, 0xFFFFFFFF, 10, x, y, "%1.1f", t);
            y += -25.0f;
            if (IsScriptRecording()) {
                FormatAndPrintText(1.0f, 0xFFFF0000, 10, x, y, "R");
            }
            y += -25.0f;
            if (!IsScriptRecording()) {
                FormatAndPrintText(1.0f, 0xFF8040FF, 10, x, y, "A: %1.1f", a);
            }
            y += -25.0f;
            if (!IsScriptRecording()) {
                FormatAndPrintText(1.0f, 0xFF4080FF, 10, x, y, "B: %1.1f", b);
            }
        }
        FinishRenderFrame();
        UpdateUIFrameTime();
        UpdateMenuJoyPads();
        FinishVideoFrame();
        if (resume) {
            resume = 0;
            PausePhysics();
        }
        if (IsKeyWaiting()) {
            u32 key = ReadKey();
            switch ((u16)key) {
            case kKeyEscape:
                done = 1;
                break;
            case '1':
                SetScriptMovieStart(t);
                DebugPrint("replay: set A point");
                break;
            case '2':
                SetMovieEndFrame(t);
                DebugPrint("replay: set B point");
                break;
            case '+':
                DebugPrint("replay: aborting movie");
                CancelScriptMovie();
                break;
            case '-':
            case '0':
                EndRecordingOnTick();
                PausePhysics();
                RestartPhysics();
                if ((u16)key == '0') {
                    sprintf(name, "m%d_", gReplayMovieCount++);
                    StartMovieRecording(name);
                    DebugPrint("replay: recording movie %sXXXX.tga", name);
                } else {
                    DebugPrint("replay: previewing movie");
                }
                SetCameraNextMode(0x19, 0, 1);
                break;
            case 'r':
                PausePhysics();
                RestartPhysics();
                StartRecordingOnTick();
                break;
            case 'p':
            case kKeyPause:
                if (IsPhysicsPaused()) {
                    ResumePhysics();
                } else {
                    PausePhysics();
                }
                SetFreezeRequested(0);
                break;
            case 's':
                resume = 1;
                SetFreezeRequested(0);
                ResumePhysics();
                break;
            case 'F':
                SetFreezeRequested(1);
                break;
            case 'f':
                SetFreezeRequested(0);
                break;
            case 't':
                SetForceCameraMovie(0);
                break;
            case 'T':
                SetForceCameraMovie(1);
                break;
            case kKeyPageUp:
                QueueNextViewTarget(0);
                break;
            case kKeyPageDown:
                QueuePrevViewTarget(0);
                break;
            case kKeyF1:
                SetCameraNextMode(4, 0, 0);
                break;
            case kKeyF2:
                SetCameraNextMode(0x11, 0, 0);
                SetDebugCameraMode(0);
                break;
            case kKeyF3:
                SetCameraNextMode(0x11, 0, 0);
                SetDebugCameraMode(1);
                break;
            case kKeyF4:
                SetCameraNextMode(0x11, 0, 0);
                SetDebugCameraMode(2);
                break;
            case kKeyF5:
                SetCameraNextMode(0x11, 0, 0);
                SetDebugCameraMode(3);
                break;
            case kKeyF6:
                SetCameraNextMode(0x11, 0, 0);
                SetDebugCameraMode(4);
                break;
            }
        }
    }
    SetForceCameraMovie(0);
}

static inline void TouchPrompts(void) {
    int now = gReplayClock.time;
    if (now - gReplayPromptTimes.touched >= 3000) {
        if (gReplayPromptTimes.SinceShown(now) >= 600) {
            gReplayPromptTimes.shown = now;
        } else {
            gReplayPromptTimes.shown = 2 * now - gReplayPromptTimes.shown - 600;
        }
    }
    gReplayPromptTimes.touched = now;
}

static inline int PromptsVisible(void) {
    int now = gReplayClock.time;
    int visible = 0;
    if (now - gReplayPromptTimes.touched < 3000 && now - gReplayPromptTimes.shown >= 600) {
        visible = 1;
    }
    return visible;
}

void RunReplay(void) {
    static u8 previousPadCapture;
    static u8 resumeAfterCapture;
    int player;
    u32 paused;
    int exiting;
    int frames;
    int newCam;
    int idle;
    int savedCam;
    int locked;
    int selection;
    int camera;
    PlainValMatrix cam;

    gReplayRequests[0] = 0;
    gReplayRequests[1] = 0;
    SetReplayRecording(0);
    LeagueGetPlayerCount();
    SetInputChannel(GetPlayerController(0));
    player = GetViewTargetCar(0);
    gReplayLayout = LoadOverlayLayout("replaylyt.val");
    gReplayScreenActive = 1;
    lbl_8055D36C = 0;
    gReplayAdvancedOverlay = 1;
    gReplayClock.Start();
    gReplayPromptTimes.shown = -600;
    gReplayPromptTimes.touched = gReplayClock.time;
    gReplayPromptTimes.visible = 1;
    gReplayAdvancedActions = 0;
    SetPhysicsSpeedMode(1);
    StartReplayAndPauseAwards();
    RestartPhysics();
    paused = 1;
    exiting = 0;
    frames = 0;
    newCam = 0;
    idle = GetMilliseconds() - 2000;
    savedCam = GetBlimpCamMode();
    locked = 0;
    gReplayResultsUp = 0;
    selection = 0;
    if (!HasEarnedGrade()) {
        selection = 1;
    }
    ResetOverlaysForReplay();
    fn_801E7E04(0, 0);
    GetMilliseconds();
    while (!exiting || frames < 60) {
        BuildReplayActions();
        if (exiting) {
            frames++;
        } else if (IsPlaybackFinished() && GetMilliseconds() > idle + 2000) {
            PausePhysics();
            RestartPhysics();
            idle = GetMilliseconds();
        }
        u32 p = IsPhysicsPaused();
        if (p != paused) {
            paused = p;
            if (!p) {
                ClearSoundPrimaryOnly();
            } else {
                SetPrimaryOnlyFlag();
            }
        }
        u32 q = IsHomeButtonActive();
        if (q != previousPadCapture) {
            previousPadCapture = q;
            if (q) {
                if (!IsPhysicsPaused()) {
                    resumeAfterCapture = 1;
                    PausePhysics();
                } else {
                    resumeAfterCapture = 0;
                }
            } else if (resumeAfterCapture) {
                ResumePhysics();
            }
        }
        if (IsKeyWaiting()) {
            u32 key = ReadKey();
            if (IsHomeButtonActive() || FindDriverIndex(GetLastKeyChannel()) < 0) {
                DebugPrint("IGNORE KEY");
                key = 0;
            }
            if ((u16)key == 'T') {
                RunDebugReplay();
            }
            if (!exiting && gReplayResultsUp) {
                if ((u16)key) {
                    TouchPrompts();
                }
                switch ((u16)key) {
                case kKeyUp:
                    if (selection > 0) {
                        selection--;
                    }
                    UpdateUIPulse(1);
                    break;
                case kKeyDown:
                    if (selection < 2) {
                        selection++;
                    }
                    UpdateUIPulse(1);
                    break;
                case kKeyEscape:
                    gReplayResultsUp = 0;
                    break;
                case '\r':
                    if (selection == 2) {
                        gReplayResultsUp = 0;
                    } else {
                        FadeOutAndEndRaceIfIdle();
                        exiting = 1;
                    }
                    break;
                }
            } else {
                if (GetWorldFadeAlpha()) {
                    key = 0;
                }
                int cmd = ReplayKeyToAction((u16)key);
                if (cmd && !fn_80008F68(cmd)) {
                    TouchPrompts();
                    if (!PromptsVisible()) {
                        cmd = 0;
                    }
                }
                if (locked && (u32)(cmd - 2) <= 3) {
                    cmd = 0;
                }
                if (cmd == 0x12) {
                    cmd = 0x10;
                    if (!gReplayAdvancedActions) {
                        cmd = 0x11;
                    }
                }
                if (!IsReplayActionAllowed(cmd)) {
                    cmd = 0;
                }
                int handled = cmd != 0;
                switch (cmd) {
                case 0:
                    break;
                case 2:
                case 3:
                case 4:
                case 5:
                    handled = 0;
                    break;
                case 6:
                    break;
                case 7:
                    locked = !locked;
                    newCam = 0;
                    break;
                case 8:
                    newCam = 1;
                    locked = 1;
                    SetDebugCameraMode(0);
                    break;
                case 9:
                    newCam = 1;
                    locked = 1;
                    SetDebugCameraMode(2);
                    break;
                case 0xA:
                    newCam = 1;
                    locked = 1;
                    SetDebugCameraMode(1);
                    break;
                case 0xB:
                    ToggleBlimpCamFlag(1);
                    break;
                case 0xC:
                    ToggleBlimpCamFlag(2);
                    break;
                case 0xD:
                    ToggleBlimpCamFlag(4);
                    break;
                case 0xE:
                    break;
                case 0xF:
                    if (GetNumPlayers() > 1) {
                        SelectNextViewCar(0);
                    }
                    break;
                case 0x13:
                    gReplayResultsUp = 1;
                    break;
                case 0x14:
                    lbl_8055D36C = 0;
                    idle = GetMilliseconds();
                    PausePhysics();
                    RestartPhysics();
                    break;
                case 0x15:
                    if (IsPhysicsPaused()) {
                        fn_801E882C();
                        ResumePhysics();
                    } else {
                        PausePhysics();
                    }
                    break;
                case 0x12:
                    gReplayAdvancedOverlay = !gReplayAdvancedOverlay;
                    break;
                case 0x10:
                    gReplayAdvancedActions = 0;
                    break;
                case 0x11:
                    gReplayAdvancedActions = 1;
                    break;
                case 0x16:
                case 0x17:
                case 0x18:
                case 0x19:
                case 0x1A:
                case 0x1B:
                    break;
                default:
                    GamePanic("control-stream replay - action %d undefined!", cmd);
                    break;
                }
                if (handled) {
                    PlayNextSound();
                }
            }
        }
        camera = GetReplayCameraInput();
        BeginRenderFrame();
        SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
        UpdateWorld();
        SetCameraNextMode(camera, 0, newCam);
        newCam = 0;
        DrawWorld(1, 0);
        GetMilliseconds();
        SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
        ResetTransformMatrix(&cam);
        SetRenderCamera(&cam);
        SetupCameraProjection(1.0f, 1000.0f, DegToRad(82.5f));
        if (exiting) {
            DrawFade2(frames / 59.0f);
            SetPrimaryOnlyFlag();
        }
        DrawLetterboxBars(0);
        int now = GetMilliseconds();
        if (!IsHomeButtonActive()) {
            gReplayClock.time += now - gReplayClock.last;
        }
        gReplayClock.last = now;
        int t = gReplayClock.time;
        if (t - gReplayPromptTimes.shown >= 600) {
            int d = t - gReplayPromptTimes.touched;
            if (d > 3000 && d < 3600) {
                gReplayPromptTimes.shown = t;
            }
        }
        if (!IsScriptMovieRunning()) {
            if (gReplayResultsUp) {
                DrawReplayResultsMenu(selection);
            } else {
                DrawReplayPrompts(camera);
            }
        }
        if (!gReplayResultsUp) {
            DrawReplayOverlay(0);
        }
        if (GetWorldFadeAlpha()) {
            FillScreen(GetWorldFadeAlpha() << 24);
        }
        FinishRenderFrame();
        UpdateUIFrameTime();
        UpdateMenuJoyPads();
        FinishVideoFrame();
    }
    SetPrimaryOnlyFlag();
    EndReplayAndResumeAwards();
    SetViewTargetCar(player, 0);
    SetDebugCameraMode(savedCam);
    if (gReplayLayout) {
        delete gReplayLayout;
    }
    gReplayLayout = 0;
    gReplayScreenActive = 0;
    SetReplayRecording(1);
    gReplayRequests[0] = selection == 1;
    gReplayRequests[1] = selection == 2;
}

void fn_80009C80(void) { RunReplay(); }

int IsReplayScreenActive(void) { return gReplayScreenActive; }

int TakeRestartRequest(void) {
    int result = !gReplayScreenActive && gReplayRequests[0];
    gReplayRequests[0] = 0;
    return result;
}

int TakeReplayRequest(void) {
    int result = !gReplayScreenActive && gReplayRequests[1];
    gReplayRequests[1] = 0;
    return result;
}
