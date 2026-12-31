// Replays: Replay on the results menu after a race (Continue, Restart, Replay) makes RunRace call ReplayRun to run the
// race again. Recording (playcar.cpp): every physics tick (1/59.94 s) outside a replay, each player truck's controls
// (steering, pedals, tilt, gear, buttons) go into an 8-byte packet the truck drives from, 36000 a player (10 min); a
// race restart starts it over; AI trucks are not recorded. Playback: recording off, results and awards locked,
// RestartPhysics restarts the race (a fade) with the same seeds, and physics drives the player trucks from the packets
// and the AI: the same race, in one view. At the last recorded tick or 4 s after the rules call the race done, it
// starts over. Controls (player 1's Wii Remote, held sideways; button keys: ReplayKeyToAction): hold the +Control Pad
// for the left, right, up or down camera (modes 12, 13, 14, 7; left and right swap when mirrored), let go for race
// camera 4; + pauses or resumes (not after the end); A restarts the replay (and unpauses); - views the next truck, AI
// too (2+ human players); 2 opens the results menu: up and down pick, 2 on Continue or Restart (race again) fades out
// and leaves, 2 on Replay or 1 closes it. Until the button legend has slid in (0.6 s), A, 2, -, 1 and B only bring it
// up; it hides 3 s after; HOME pauses. Not for players: the debug replay, a keyboard developer tool opened by
// 'T'. This build reads no keyboard (keybd.cpp) and no remote button sends 'T' in a replay (in a race, - does), so only
// a 'T' pressed as a race ends and still queued could open it. Dead: every other action (lock, debug and blimp cameras,
// overlay switch, so 1 and B only wake the legend), TakeReplayRequest (never true), DrawContinuePrompt, WarnDiverged.
// Talks to: gameloop, overlay, playcar, joy, physics, world, cscript, blimpcam.
#include "game/overlay.h"
#include "game/cscript.h"
#include "game/csreplay.h"
#include <stdio.h>
#include "game/simplearray.h"
#include "game/common.h"
#include "game/ovlayout.h"
#include "game/replay.h"
#include "game/league.h"
#include "game/cammgr.h"
#include "game/driver.h"
#include "game/physics.h"
#include "game/keybd.h"
#include "game/vidsetup.h"
#include "game/kernel.h"
#include "game/homebtn.h"
#include "game/uidraw.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/log.h"
#include "game/locale.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/ilayout.h"
#include "game/locstring.h"
#include "game/raceopts.h"
#include "game/joy.h"
#include "macros.h"
#include "game/blimpcam.h"

#include "game/layoutoffset.h"
#include "game/clamp01.h"
#include "game/joydir.h"
#include "game/keycode.h"
#include "game/dashhelper.h"
#include "game/sound.h"
#include "game/phystask.h"
#include "game/uiapi.h"
#include "game/awards.h"
#include "game/loadtimer.h"

int IsPlaybackFinished(void);

// The replay viewer's actions (ActionPrompt::action, RunReplay's switch). The named ones are the actions the prompts
// list, named by their labels (Replay:CAMERAS ...); the d-pad camera actions (2-5) and the others stay numbers.
enum ReplayAction {
    kReplayCameras = 0x1,           // Replay:CAMERAS, the d-pad; it lets in the d-pad actions 2-5
    kReplayChangeCar = 0xF,         // Replay:CHANGE_CAR, with more than one player
    kReplayBasicOverlay = 0x10,     // Replay:BASIC_OVERLAY; only in the advanced set, never used
    kReplayAdvancedOverlay = 0x11,  // Replay:ADVANCED_OVERLAY, asked for by the 1 button; never allowed
    kReplayExit = 0x13,             // Replay:EXIT: brings up the results
    kReplayRestart = 0x14,          // Replay:RESTART
    kReplayPause = 0x15             // Replay:PAUSE, pause or resume
};
struct ActionPrompt {
    // A kReplay* code; the prompt shows when gReplayActionList has it.
    s32 action;         // offset 0x0
    const char* glyph;  // offset 0x4
    // The localized text, filled in by LabelInit the first time DrawReplayPrompts has a layout.
    const char* label;  // offset 0x8
};


struct PromptTimes {
    // Set by RunReplay, never read.
    u8 visible;  // offset 0x0
    // Returns replay milliseconds since the prompt animation's last start or adjusted start time.
    s32 SinceShown(s32 now) const { return now - shown; }
    // Replay clock time the prompts' latest 600 ms slide, in or out, began.
    s32 shown;   // offset 0x4
    // Replay clock time of the last key press; the prompts stay 3 s after it.
    s32 touched; // offset 0x8
};

struct ReplayClock {
    // Saves the current millisecond reading as the replay clock baseline and zeros elapsed time.
    void Start(void) {
        last = GetMilliseconds();
        time = 0;
    }
    // GetMilliseconds at the last frame.
    s32 last;  // offset 0x0
    // Milliseconds since the replay screen started, not counting time in the HOME menu.
    s32 time;  // offset 0x4
};

FixedSimpleArray<s32, 28> gReplayActionList;
PromptTimes gReplayPromptTimes;

u8 lbl_8055D36C;  // written, never read
u8 gReplayScreenActive;  // replay running
s32 gReplayAdvancedActions;  // advanced action set; stays 0 (see top)
ILayout* gReplayLayout;
bool gReplayRequests[2];  // restart / replay requested
u8 gReplayResultsUp;     // results menu up
ReplayClock gReplayClock;


bool gReplayAdvancedOverlay = 1;  // written, never read

// Rebuilds the list of actions the viewer accepts now: change car (with more than one player), then the basic or
// advanced set, then the d-pad camera actions whenever action 1 is in the list.
void BuildReplayActions(void) {
    static const s32 multi[] = {kReplayChangeCar};
    static const s32 basic[] = {kReplayCameras, kReplayPause, kReplayRestart, kReplayExit};
    static const s32 advanced[] = {kReplayCameras, kReplayPause, kReplayRestart, kReplayExit, kReplayBasicOverlay};
    // The D-pad actions, then the remaining replay action IDs, which nothing here pushes.
    static const s32 dpad[] = {0x2, 0x3, 0x4, 0x5};
    static const s32 other[] = {0xE, 7, 8, 9, 0xA, 0xB, 0xC, 0xD, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B};

    gReplayActionList.Clear();
    if (GetNumPlayers() > 1) {
        for (s32 i = 0; i < sizeof(multi) / sizeof(multi[0]); i++) {
            gReplayActionList.Push(multi[i]);
        }
    }
    if (!gReplayAdvancedActions) {
        for (s32 i = 0; i < sizeof(basic) / sizeof(basic[0]); i++) {
            gReplayActionList.Push(basic[i]);
        }
    } else {
        for (s32 i = 0; i < sizeof(advanced) / sizeof(advanced[0]); i++) {
            gReplayActionList.Push(advanced[i]);
        }
    }
    for (int j = 0; j < gReplayActionList.count; j++) {
        if (gReplayActionList[j] == kReplayCameras) {
            for (s32 i = 0; i < sizeof(dpad) / sizeof(dpad[0]); i++) {
                gReplayActionList.Push(dpad[i]);
            }
            break;
        }
    }
}

// True when the action is in the current list.
int IsReplayActionAllowed(s32 action) {
    for (int i = 0; i < gReplayActionList.count; i++) {
        if (action == gReplayActionList[i]) {
            return 1;
        }
    }
    return 0;
}

// Flips one flag bit of the blimp camera.
void ToggleBlimpCamFlag(u32 bit) {
    u32 flags = GetBlimpCamFlags();
    SetBlimpCamFlags(flags & bit ? flags & ~bit : flags | bit);
}

// Tests the single-player mirror flag (mask 2) to swap left and right in replay controls and camera labels.
int IsMirrorMode(void) { return (GetWorldRaceOpts()->flags >> 1) & 1; }


ActionPrompt gReplayPrompts[7] = {
    {kReplayCameras, "\\dpad", NULL},
    {kReplayChangeCar, "\\minus", NULL},
    {kReplayPause, "\\plus", NULL},
    {kReplayRestart, "\\A", NULL},
    {kReplayExit, "\\2", NULL},
    {kReplayBasicOverlay, "\\1", NULL},
    {kReplayAdvancedOverlay, "\\1", NULL},
};
// Draws the button legend from replaylyt.val (5 rows): the prompts for the allowed actions slide in over 600 ms and out
// again 3 s after the last press that shows them (not the d-pad or +). Also the title (the paused title blinks) and
// the name of a held camera (none for camera 4), with left and right swapped when the race is mirrored.
void DrawReplayPrompts(int camera) {
    // The prompt being listed and its action.
    struct PromptIter {
        s32 action;
        ActionPrompt* prompt;
    };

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
            t = Clamp(t, 0.0f, 1.0f);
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
            // Runs once, on the first DrawReplayPrompts call with a layout: sets the 7 prompt labels from Replay: text.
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
            for (i = 0; i < 7; i++) {
                PromptIter it = {gReplayPrompts[i].action, &gReplayPrompts[i]};
                for (int j = 0; j < gReplayActionList.count; j++) {
                    if (it.action == gReplayActionList[j]) {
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
            if (camera == kCamRight && IsMirrorMode()) {
                camera = kCamLeft;
            } else if (camera == kCamLeft && IsMirrorMode()) {
                camera = kCamRight;
            }
            switch (camera) {
            case kCamRight:
                DrawLayoutTextF(gReplayLayout, "camera_type", "%s", GetLocalizedString("Replay:CAMERA_RIGHT"));
                break;
            case kCamLeft:
                DrawLayoutTextF(gReplayLayout, "camera_type", "%s", GetLocalizedString("Replay:CAMERA_LEFT"));
                break;
            case kCamUp:
                DrawLayoutTextF(gReplayLayout, "camera_type", "%s", GetLocalizedString("Replay:CAMERA_UP"));
                break;
            case kCamDown:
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

// CamMode: game/cammgr.h.

// Reads remote 0's d-pad to pick a camera: left, right, down and up give modes 12, 13, 7 and 14 (12 and 13 swap when
// mirrored), letting go gives race camera 4. A change from mode 4 is taken at once, any other after 1 s in the mode.
int GetReplayCameraInput(void) {
    static s32 camMode = 4;
    int prev = camMode;
    JoyStatus pad;

    if (!gReplayResultsUp && !IsHomeButtonActive() && ReadJoyStatus(&pad, 0)) {
        u32 dir = pad.dir;
        if (dir == kJoyLeft) {
            camMode = IsMirrorMode() ? kCamRight : kCamLeft;
        } else if (dir == kJoyRight) {
            camMode = IsMirrorMode() ? kCamLeft : kCamRight;
        } else if (dir == kJoyDown) {
            camMode = kCamDown;
        } else if (dir == kJoyUp) {
            camMode = kCamUp;
        }
        int any = pad.dir == 1 || pad.dir == 2 || pad.dir == 4 || pad.dir == 8;
        if (!any && gReplayCameraModeTime > 1.0f && camMode != 4) {
            camMode = 4;
        }
        if (camMode != prev && (gReplayCameraModeTime > 1.0f || prev == 4)) {
            gReplayCameraModeTime = 0.0f;
        } else {
            camMode = prev;
        }
        gReplayCameraModeTime += kFrameTime;
    }
    return camMode;
}

// Turns a key into a replay action number (0 = none). The Wii Remote's buttons arrive as keys (joy.cpp menu map):
// 2 = Enter, 1 = Escape, A = PageUp, + = Pause, - = Space, B = 'o'; the +Control Pad gives arrows. Others: keyboard.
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

// Camera d-pad and pause actions work even while the prompts are hidden; other keys first bring the prompts up.
int ReplayActionBypassesPrompts(int action) {
    switch (action) {
    case 2:
    case 3:
    case 4:
    case 5:
    case kReplayPause:
        return 1;
    }
    return 0;
}

// Not referenced in the final game; kept for their strings.
static void DrawContinuePrompt(void) { DebugPrint("Press START to continue"); }

// Unused replay divergence warning. Its debug message would produce no output.
static void WarnDiverged(void) { DebugPrint("Replay has diverged!"); }

// Developer tool, opened by key 'T' in a replay (no replay button sends it; see top): replays from the start with the
// time and the A and B clip points on screen. Keys: 1 and 2 set A and B, 0 records the clip as numbered .tga frames,
// '-' previews it, '+' aborts it, r restarts, p or Pause (+ button) pauses or resumes, s steps one frame, F/f freeze
// on/off, t/T forced camera movie off/on, page up (A) and down change the viewed car, F1-F6 cameras, Escape (1) leaves.
void RunDebugReplay(void) {
    char name[80];
    ValMatrix cam;

    DebugPrint("debug replay!");
    SetPhysicsSpeedMode(kPhysicsRealTime);
    SetForceCameraMovie(1);
    int done = 0;
    PausePhysics();
    RestartPhysics();
    StartRecordingOnTick();
    u32 paused = IsPhysicsPaused() == 0;
    int resume = 0;
    // Main debug-replay loop: sync audio pause state, render the world, and draw A/B markers.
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
        SetupCameraProjection(1.0f, 1000.0f, DegToRad(kDefaultFovDeg));
        // Hide the time and recording overlay only while a running movie is inside the inclusive A/B range
        f32 a = 0.0f;
        f32 b = 0.0f;
        GetScriptMovieRange(&a, &b);
        f32 t = GetWorldTime();
        int inRange = t >= a && t <= b;
        if (!IsScriptMovieRunning() || !inRange) {
            f32 x = 0.5f * gScreenWidth - 20.0f;
            f32 y = 0.5f * gScreenHeight - 20.0f;
            FormatAndPrintText(1.0f, 0xFFFFFFFF, 10, x, y, "%1.1f", t);
            y += -25.0f;
            if (IsScriptRecording()) {
                FormatAndPrintText(1.0f, 0xFFFF0000, 10, x, y, "R");  // align top right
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
        // Handle debug keyboard shortcuts (A/B clip marks, TGA movie capture, stepping, cameras).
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
                SetCameraNextMode(kCamAnimation, 0, 1);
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
            // Single-step resumes now and pauses again after the next video frame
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
                SetCameraNextMode(kCamBlimp, 0, 0);
                SetDebugCameraMode(0);
                break;
            case kKeyF3:
                SetCameraNextMode(kCamBlimp, 0, 0);
                SetDebugCameraMode(1);
                break;
            case kKeyF4:
                SetCameraNextMode(kCamBlimp, 0, 0);
                SetDebugCameraMode(2);
                break;
            case kKeyF5:
                SetCameraNextMode(kCamBlimp, 0, 0);
                SetDebugCameraMode(3);
                break;
            case kKeyF6:
                SetCameraNextMode(kCamBlimp, 0, 0);
                SetDebugCameraMode(4);
                break;
            }
        }
    }
    SetForceCameraMovie(0);
}

// Notes a key press: restarts the slide-in of the prompts if they were hidden, and starts the 3 second timer.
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

// Tests touch age < 3000 ms and show age >= 600 ms. The only caller has just set the touch age to zero.
static inline int PromptsVisible(void) {
    int now = gReplayClock.time;
    return now - gReplayPromptTimes.touched < 3000 && now - gReplayPromptTimes.shown >= 600;
}

// The replay screen: recording off, results and awards locked, physics restarted so the race plays again. Each frame:
// a restart once playback is finished (at most every 2 s), pause and HOME sync, one key (to the results menu when it is
// up, else a replay action), camera, world, the 60-frame exit fade, then over it the prompts and overlay, or the menu.
// End: UI sounds only, viewed car and blimp camera restored, recording on, the choice left for TakeRestartRequest.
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
    ValMatrix cam;

    // Initialize replay layout, clock, prompt timers, physics playback, and menu selection.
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
    SetPhysicsSpeedMode(kPhysicsRealTime);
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
    SetWorldViewMode(0, 0);
    GetMilliseconds();
    // Main replay loop: handle exit fade countdown, auto-restart, and pause/HOME-menu sync.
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
        // Read input and handle results-menu navigation when the menu is open.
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
                // Map key to a replay action and dispatch camera/playback/UI commands.
                if (GetWorldFadeAlpha()) {
                    key = 0;
                }
                int cmd = ReplayKeyToAction((u16)key);
                if (cmd && !ReplayActionBypassesPrompts(cmd)) {
                    TouchPrompts();
                    if (!PromptsVisible()) {
                        cmd = 0;
                    }
                }
                if (locked && (u32)(cmd - 2) <= 3) {
                    cmd = 0;
                }
                if (cmd == 0x12) {
                    cmd = kReplayBasicOverlay;
                    if (!gReplayAdvancedActions) {
                        cmd = kReplayAdvancedOverlay;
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
                case kReplayChangeCar:
                    if (GetNumPlayers() > 1) {
                        SelectNextViewCar(0);
                    }
                    break;
                case kReplayExit:
                    gReplayResultsUp = 1;
                    break;
                case kReplayRestart:
                    lbl_8055D36C = 0;
                    idle = GetMilliseconds();
                    PausePhysics();
                    RestartPhysics();
                    break;
                case kReplayPause:
                    if (IsPhysicsPaused()) {
                        MarkWorldResumed();
                        ResumePhysics();
                    } else {
                        PausePhysics();
                    }
                    break;
                case 0x12:
                    gReplayAdvancedOverlay = !gReplayAdvancedOverlay;
                    break;
                case kReplayBasicOverlay:
                    gReplayAdvancedActions = 0;
                    break;
                case kReplayAdvancedOverlay:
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
                    PlayDashPressSound();
                }
            }
        }
        // Update world camera and render the replay scene with fade and letterbox bars.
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
        SetupCameraProjection(1.0f, 1000.0f, DegToRad(kDefaultFovDeg));
        if (exiting) {
            DrawFade2(frames / 59.0f);
            SetPrimaryOnlyFlag();
        }
        DrawLetterboxBars(0);
        // Advance replay clock, draw results menu or prompts/overlay, and present frame.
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
    // Restore the camera and recording (sound stays UI-only), free the layout, and record the exit choice.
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

// Runs one post-race replay session, leaving the game loop to repeat it if requested.
void ReplayRun(void) { RunReplay(); }

// Reports whether the replay screen is open, including setup and cleanup around control playback.
int IsReplayScreenActive(void) { return gReplayScreenActive; }

// True once after the replay screen closes with menu selection 1 (Restart: RunRace runs the race again).
int TakeRestartRequest(void) {
    int result = !gReplayScreenActive && gReplayRequests[0];
    gReplayRequests[0] = 0;
    return result;
}

// True once after the replay screen closes with menu selection 2 (Enter on item 2 closes the menu, so this is not
// seen in practice).
int TakeReplayRequest(void) {
    int result = !gReplayScreenActive && gReplayRequests[1];
    gReplayRequests[1] = 0;
    return result;
}
