// Race overlays (made and run here): what each player sees over the 3D view. ChooseOverlays gives each player, each
// frame, the first of: the intro while car 0 is on the grid (DState mode 1, until "green flag!"); the results once the
// closure (finish screen) is done; the closure for a finished player (the mode says it stopped; Excite, Freestyle,
// Crush: also mode 3 = finished, or impaired); else the HUD. The mode (the event's master, amaster.cpp; every type has
// bit 0x200) draws the intro (stars needed, time limit), its HUD after RacingOverlay's parts (racing.cpp, by the mode's
// overlay flags; all: heat gauge) and the finish screen, with its Continue prompt. Excite (betarace.cpp): intro also
// laps; HUD lap, place, WRONG WAY (overlay bit 0x200 + deity flag 4), "Press A to Reset" when stuck (0x400), map, star
// score, stunts, time; finish: result animation or OUT OF TIME. Tutorials: the same minus intro text, lap, place,
// score, time. Zone (zone.cpp): map, level, timer, score, gate stars. Freestyle (ringchal.cpp): Reset, map, timer,
// score, rings. Crush (crushmaster.cpp): radar, kills, time left, kill texts, score. All three end on a results panel.
// Results (player 0's keys): a lone player first sees the records page (X once its animation ends), then the menu:
// Next, Retry (preselected if a lone player never got the grade), View Replay. X: EndRaceFromResults fades out to race
// state 3 (physics runs on); then gameloop.cpp returns (Next), reruns or replays. Never happens (US): RacingOverlay
// score (gShowScore 0), the plain intro, the closure's HUD, "impaired" text, interlude (editor only), pre-race,
// post-race, kiosk (never made), times page (no such type), DrawContinue (no caller), stick debug, PA test (never set).
// Talks to: gameloop, amaster, racing (HUD), awards, replay, physics, stdoverlay, dashhelper, ovlayout, loading.
#include "game/namedcam.h"
#include "game/overlay.h"
#include "game/amaster.h"
#include "game/loading.h"
#include "game/interlude.h"
#include "game/mem.h"
#include "game/vidsetup.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "game/common.h"
#include "game/mixer.h"
#include "game/ovlayout.h"
#include "game/layoutart.h"
#include "game/replay.h"
#include "game/league.h"
#include "game/carrival.h"
#include "game/physics.h"
#include "game/options.h"
#include "game/keybd.h"
#include "game/gameloop.h"
#include "game/cmdline.h"
#include "game/kernel.h"
#include "game/escape.h"
#include "game/stdoverlay.h"
#include "game/uidraw.h"
#include "game/mrender.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/halfblack.h"
#include "game/joy.h"
#include "game/raceinfo.h"
#include "game/gamemode.h"
#include "game/textelem.h"
#include "game/ilayout.h"
#include "game/raceopts.h"
#include "game/physstate.h"
#include "game/raceprog.h"
#include "game/carbody.h"
#include "game/carinfo.h"
#include "game/gamedb.h"
#include "game/dashhelper.h"
#include "macros.h"
#include "game/controls.h"
#include "game/world.h"
#include "game/tutorial.h"
#include "game/awards.h"
#include "game/popup.h"
#include "game/binding.h"


// Two AI grid-start tuning constants read by aidriver.
extern const f32 kGridStartLeadFactor = 4.0f;
extern const f32 kGridRowStartDelay = 4.0f;

// Saves the viewport and sets a new one; the destructor restores it (mrender.cpp).
#include "game/viewport.h"

#include "game/gameoverlay.h"
#include "game/mathutil.h"

#include "game/racingoverlay.h"
#include "game/eventtype.h"
#include "game/keycode.h"

struct FrameTimes {
    // Zeroed by ResetFrameTimes, never read. The next three are also set only there and never read.
    f32 values[128];  // offset 0x0
    s32 unk200;       // offset 0x200
    s32 resetTime;    // offset 0x204
    s32 unk208;       // offset 0x208
};

struct RetryFlags {
    // The results menu's choice: restart = replay was picked, retry = restart. Both count only while active.
    u8 restart;  // offset 0x0
    u8 active;   // offset 0x1
    u8 retry;    // offset 0x2
};



extern RetryFlags gResultsChoice;
extern s32 gOverlayLastTime;

// Unused pre-race overlay check. Mode zero would keep Reset from marking the wait complete.
static inline int IsLongIntroMode(void) { return GetPhysicsMode() == kPhysModeLongIntro; }

// Reads the cached millisecond timestamp on the replay screen and the current clock otherwise.
static inline int GetTime(void) { return IsReplayScreenActive() ? gOverlayLastTime : GetMilliseconds(); }

// The closure screen's base: adds the "done" query and the continue prompt, both pure here (null slots in the
// original link); ClosureOverlay defines them.
class EndOverlay : public GameOverlay {
public:
    // Adds no setup to the base of the race closure overlay. ClosureOverlay resets its own timers.
    EndOverlay(void) {}
    virtual int IsDone(void) = 0;         // 0x38
    virtual void DrawContinue(void) = 0;  // 0x3C
};

namespace {
struct OverlayConstant { f32 value; };

extern const f32 kOverlayFullScale;
extern const f32 kOverlayNoTime;
extern const f32 kOverlayStartSoundThreshold;
extern const f32 kOverlayOffscreen;
extern const f32 kOverlaySlideDistance;
extern const f32 kOverlayRestartDelay;
extern const f32 kOverlayReplayDelay;
extern const f32 kOverlayBackdropLeft;
extern const f32 kOverlayBackdropTop;
extern const f32 kOverlayBackdropWidth;
extern const f32 kOverlayBackdropHeight;
extern const f32 kOverlayPulseFrequency;
extern const f32 kOverlaySecondsPerMillisecond;
extern const f32 kOverlaySlideDuration;
} // namespace

class ClosureOverlay : public EndOverlay {
public:
    // Starts race closure unfinished with all four player times and the end time set to -1.
    ClosureOverlay(void) { Reset(); }
    virtual void Enter(void);
    // Clears the done flag and resets all four player times and the end time to kOverlayNoTime.
    virtual void Reset(void) {
        done = 0;
        for (int i = 0; i < 4; i++) {
            times[i] = kOverlayNoTime;
        }
        endTime = kOverlayNoTime;
    }
    virtual void ChooseCamera(void);
    virtual void Draw(void);
    virtual void DrawPlayer(int player);
    virtual int HandleKey(int player, u32 type, int key);
    virtual void DrawContinue(void);
    virtual int IsDone(void);
    virtual const char* GetName(void);

    // Returns true once race time has passed the current player's nonnegative closure entry time.
    int Finished(void) {
        f32 t = times[gRaceInfo->player];
        return t >= 0.0f && gRaceInfo->time - t > 0.0f;
    }
    void ShowMessage(int player);

    // Race time each player finished, -1 until then.
    f32 times[4];  // offset 0x4
    bool done;     // offset 0x14
    // Race time when all players had finished; never read.
    f32 endTime;   // offset 0x18
};

class ArenaIntroOverlay : public GameOverlay {
public:
    // Calls the empty GameOverlay reset when event flag 0x200 selects the arena intro.
    ArenaIntroOverlay(void) { Reset(); }
    virtual ~ArenaIntroOverlay(void);
    virtual void Draw(void);
    virtual int IsFullScreen(void);
    virtual const char* GetName(void);
};

class IntroOverlay : public GameOverlay {
public:
    virtual void Draw(void);
    virtual int HandleKey(int player, u32 type, int key);
    virtual const char* GetName(void);
};

struct OverlayMenuRow {
    // 0 continue, 1 restart, 2 replay.
    s32 index;           // offset 0x0
    // Slide-in offset added to the element's x.
    f32 x;               // offset 0x4
    // Names of the text and button elements in resmenu_lyt.val.
    const char* text;    // offset 0x8
    const char* button;  // offset 0xC
};

class ResultsOverlay : public GameOverlay {
public:
    // Which page is up: the times (never), the records page (kPageSecond, DrawAwards), the menu.
    enum Page { kPageNone, kPageTimes, kPageSecond, kPageMenu };
    ResultsOverlay(void);
    virtual ~ResultsOverlay(void);
    virtual void Enter(void);
    // Deactivates the results choice and sets the displayed page to kPageNone.
    virtual void Reset(void) {
        gResultsChoice.active = 0;
        shown = kPageNone;
    }
    virtual void Draw(void);
    virtual int IsFullScreen(void);
    virtual void ChooseCamera(void);
    virtual int HandleKey(int player, u32 type, int key);
    virtual const char* GetName(void);

    // Changes shown and records the current time in start only when the requested page differs from shown.
    void SetState(Page s) {
        if (s != shown) {
            shown = s;
            start = GetTime();
        }
    }
    void MoveSelection(int dir);
    int HandleMenuKey(int player, u32 type, int key);
    void DrawMenu(void);
    void DrawTimes(void);

    Page state;      // offset 0x4, the page wanted
    Page shown;      // offset 0x8, the page showing
    // GetTime() (ms) when the page was last set; times the slide-in.
    s32 start;       // offset 0xC
    // 0 continue, 1 restart, 2 replay.
    s32 selection;   // offset 0x10
    gArtSet* art;         // offset 0x14
    // "popup1.art": loaded and released, never drawn.
    gArtSet* popup;       // offset 0x18
    ILayout* layout;  // offset 0x1C
};

class ReplayOverlay : public GameOverlay {
public:
    virtual void Draw(void);
};

class ArenaOverlay : public GameOverlay {
public:
    virtual void Draw(void);
    virtual int HandleKey(int player, u32 type, int key);
    virtual const char* GetName(void);
};

class KioskDeadDriverOverlay : public GameOverlay {
public:
    virtual void Draw(void);
    virtual void ChooseCamera(void);
    virtual const char* GetName(void);
};

// Common query interface for the race overlays.
class WaitOverlay : public GameOverlay {
public:
    // Unused base of the pre-race and post-race waits. Leaves completion state to the derived overlays.
    WaitOverlay(void) {}
    virtual int IsDone(void) = 0;         // 0x38
};

class InterludeOverlay : public GameOverlay {
public:
    virtual void Draw(void);
    virtual const char* GetName(void);
};

class ArenaPreRaceOverlay : public WaitOverlay {
public:
    // Unused pre-race overlay. Clears both completion flags and requests physics mode 0 with reset flag 0x1000.
    ArenaPreRaceOverlay(void) {
        done = 0;
        intro_draw_finished = 0;
        StartPhysicsMode(0x1000, 0);
    }
    virtual void Reset(void);
    virtual void ChooseCamera(void);
    virtual int IsDone(void);
    virtual void Draw(void);
    virtual int HandleKey(int player, u32 type, int key);
    virtual const char* GetName(void);

    bool done;  // offset 0x4
    bool intro_draw_finished;  // offset 0x5
};

class ArenaPostRaceOverlay : public WaitOverlay {
public:
    // Unused post-race overlay. Starts unfinished until its draw path reports completion.
    ArenaPostRaceOverlay(void) { done = 0; }
    virtual void Reset(void);
    virtual int IsDone(void);
    virtual void ChooseCamera(void);
    virtual void Draw(void);
    virtual int HandleKey(int player, u32 type, int key);
    virtual const char* GetName(void);

    u8 done;  // offset 0x4
};

struct PlayerOverlays {
    // next is wanted this frame; cur is the one drawn last, told Leave() when they differ.
    GameOverlay* next;    // offset 0x0
    GameOverlay* cur;     // offset 0x4
    // The player's RacingOverlay, 0 past numPlayers.
    GameOverlay* racing;  // offset 0x8
    // The normal overlay to go back to: the arena one, else racing.
    GameOverlay* active;  // offset 0xC
};

struct Overlays {
    GameOverlay* interlude;          // offset 0x0
    // preRace and postRace are always 0: no mode's HasPreRace or HasPostRace returns 1.
    WaitOverlay* preRace;            // offset 0x4
    WaitOverlay* postRace;           // offset 0x8
    GameOverlay* intro;              // offset 0xC
    PlayerOverlays players[4];       // offset 0x10
    // Shared by all players in arena events (type bit 0x200), else 0.
    GameOverlay* arena;              // offset 0x50
    GameOverlay* replay;             // offset 0x54
    EndOverlay* closure;             // offset 0x58
    GameOverlay* results;            // offset 0x5C
    // Always 0.
    GameOverlay* extraOverlay;       // offset 0x60
};

const char* gResetButtonName = "the  A  Button";
// Unused button label. Returns the literal Square button wording without looking up a controller binding.
static const char* GetClassicButtonName(void) { return "the  Square  button"; }
f32 gOverlayEffectsVolume = 1.0f;


RetryFlags gResultsChoice;
GameOverlay* gResultsOverlay;
s32 gOverlayLastTime;
f32 gOverlayFrameTime;

FrameTimes gFrameTimes;
RaceInfo gRaceInfoData;

Overlays gOverlaySet;
// The startup code sets gRaceInfo to point at gRaceInfoData.
static inline RaceInfo* GetRaceInfo(void) { return &gRaceInfoData; }
RaceInfo* gRaceInfo = GetRaceInfo();
VolumeHandle* gDashboardVolumeHandle;

// Unused: (see top) DrawRaceOverlay calls it only when GetControllerConfig() is 3, and only 0 is ever set. Would queue
// a 10 by 10 rectangle of colour 0x800000FF at (300 * stick x, 200 * stick y) when controller 0 reads.
static void DrawStickDebug(void) {
    JoyStatus v;
    if (ReadJoyStatus(&v, 0)) {
        f32 r = 10.0f;
        f32 stickX = v.x;
        f32 xScale = 300.0f;
        f32 x = xScale * stickX;
        f32 y = 200.0f * v.y;
        f32 xx = stickX * stickX;
        f32 mag = xx + Sq(v.y);
        f32 len = sqrt(mag);
        QueueColoredRectangle(x, y, r, r, 0x800000FF);
    }
}

// Third empty hook after the race overlay drawing decision, immediately before fn_80005460.
static void fn_8000545C(void) {}

// Last empty hook before DrawRaceOverlay checks controller configuration 3 for stick debugging.
static void fn_80005460(void) {}

// Takes the physics mode; the race info is split with two or more cars in mode 2, and not active in mode 0.
void InitRaceInfo(void) {
    gRaceInfoData.mode = GetPhysicsMode();
    gRaceInfoData.split = 0;
    if (gRaceInfoData.mode == 2 && GetRealCarSlotCount() > 1) {
        gRaceInfoData.split = 1;
    }
    gRaceInfoData.active = 1;
    if (gRaceInfoData.mode == 0) {
        gRaceInfoData.active = 0;
    }
}

// Clears the frame time table and unk200 and unk208, and notes the time of the reset.
void ResetFrameTimes(void) {
    int i;
    for (i = 0; i < sizeof(gFrameTimes.values) / sizeof(gFrameTimes.values[0]); i++) {
        gFrameTimes.values[i] = 0.0f;
    }
    gFrameTimes.unk200 = 0;
    gFrameTimes.resetTime = GetMilliseconds();
    gFrameTimes.unk208 = 0;
}

// Tests for the shared arena overlay created when the event type includes 0x200.
int HasArenaOverlay(void) { return gOverlaySet.arena != 0; }

// 1 when the car the player's camera follows (GetViewTargetCar) is not racing (IsCarRacing); with event type flag 0x100
// also when that car's mode is 3 or it is impaired.
int IsPlayerFinished(int player) {
    u32 flags = GetWorldRaceOpts()->type;
    int index = GetViewTargetCar(player);
    CarInfo* r = GetCarInfoByIndex(index);
    if (!IsCarRacing(index)) {
        return 1;
    }
    if (flags & 0x100) {
        return r->params.mode == 3 || r->params.impaired;
    }
    return 0;
}

// Whether every player is finished.
int AreAllPlayersFinished(void) {
    int i;
    for (i = 0; i < gRaceInfo->numPlayers; i++) {
        if (!IsPlayerFinished(i)) {
            return 0;
        }
    }
    return 1;
}

// Asks the shared closure screen whether to advance to results once the intro test fails.
int IsClosureOverlayDone(void) { return gOverlaySet.closure->IsDone(); }

// Selects the intro while car zero's mode is 1, regardless of which car a view follows.
int IsRaceIntroPending(void) { return GetCarInfoByIndex(0)->params.mode == 1; }

// Sets one player's next overlay. A change enters the new overlay after leaving any previous one.
void SetPlayerNextOverlay(int player, GameOverlay* overlay) { gOverlaySet.players[player].next = overlay; }

// Sets the next overlay of every player.
void SetNextOverlay(GameOverlay* overlay) {
    int n = gRaceInfo->numPlayers;
    int i;
    for (i = 0; i < n; i++) {
        SetPlayerNextOverlay(i, overlay);
    }
}

// Fills the race info for the player: their view car, its racer record, truck and stats, and the arena overlay flags.
void SetRaceInfoPlayer(int player) {
    CarInfo* racer;
    gRaceInfoData.player = player;
    gRaceInfoData.view = GetViewCar(player);
    racer = GetCarInfo(gRaceInfoData.view);
    gRaceInfoData.racer = racer;
    gRaceInfoData.truck = racer->draw;
    gRaceInfoData.stats = &racer->params;
    gRaceInfoData.flags = GetArenaOverlayFlags(player);
    if (HasArenaOverlay()) {
        IsCarRacing(gRaceInfoData.view);
    }
}

// The enable flag stays clear. Even if set, UIDrawStrippedOverlay has an empty body.
void DrawOverlayUiHook(void) {
    if (gUIStrippedOverlayEnabled) {
        UIDrawStrippedOverlay();
    }
}

// Picks every player's next overlay, the first that applies: the interlude (physics flag 0x4000; never), the pre-race
// one (never made), the intro while car 0's mode is 1, and once the closure is done the post-race one (never made),
// then the results. Otherwise each player gets the closure when finished, else their active overlay (the arena one).
void ChooseOverlays(void) {
    int n;
    int i;
    if (GetPhysicsFlags() & 0x4000) {
        SetNextOverlay(gOverlaySet.interlude);
    } else if (gOverlaySet.preRace && !gOverlaySet.preRace->IsDone()) {
        SetNextOverlay(gOverlaySet.preRace);
    } else if (IsRaceIntroPending()) {
        SetNextOverlay(gOverlaySet.intro);
    } else if (IsClosureOverlayDone()) {
        if (gOverlaySet.postRace && !gOverlaySet.postRace->IsDone()) {
            SetNextOverlay(gOverlaySet.postRace);
        } else {
            SetNextOverlay(gOverlaySet.results);
        }
    } else {
        n = gRaceInfo->numPlayers;
        for (i = 0; i < n; i++) {
            if (IsPlayerFinished(i)) {
                SetPlayerNextOverlay(i, gOverlaySet.closure);
            } else {
                SetPlayerNextOverlay(i, gOverlaySet.players[i].active);
            }
        }
    }
}

// When a view changes overlays, leave the old one if present and enter the new one.
// First draw each overlay in its own view, drawing a full-screen overlay only for the first view.
// Then draw each player's overlay details over the whole screen. In both passes the overlay can choose
// the camera, even after the end-of-race fade when both passes skip drawing the overlays.
// Runs but does nothing: the dashboard row check after each view in both passes finds no rows to draw.
void DrawOverlays(void) {
    int i;
    int n = GetViewCount();
    GameOverlay* overlay2;
    GameOverlay* overlay;
    int j;
    s32 x;
    s32 y;
    s32 w;
    s32 h;

    for (i = 0; i < n; i++) {
        SetRaceInfoPlayer(i);
        overlay = gOverlaySet.players[i].next;
        if (gOverlaySet.players[i].cur != overlay) {
            if (gOverlaySet.players[i].cur) {
                gOverlaySet.players[i].cur->Leave();
            }
            overlay->Enter();
            gOverlaySet.players[i].cur = overlay;
        }
        ClearDashRows();
        if (overlay->IsFullScreen()) {
            x = 0;
            y = 0;
            w = gScreenWidth;
            h = gScreenHeight;
        } else {
            GetViewRect(&x, &y, &w, &h, i);
        }
        Viewport vp(x, y, w, h);
        overlay->ChooseCamera();
        if (GetRaceState() != 3) {
            IsEscapeMenuActive();
            if (!overlay->IsFullScreen() || i == 0) {
                overlay->Draw();
            }
        }
        DrawPlayerDashRows(gRaceInfo->player);
        FlushDashDrawing();
    }
    for (j = 0; j < n; j++) {
        SetRaceInfoPlayer(j);
        overlay2 = gOverlaySet.players[j].next;
        ClearDashRows();
        Viewport vp2(0, 0, gScreenWidth, gScreenHeight);
        overlay2->ChooseCamera();
        if (GetRaceState() != 3) {
            IsEscapeMenuActive();
            overlay2->DrawPlayer(j);
        }
        DrawPlayerDashRows(gRaceInfo->player);
        FlushDashDrawing();
    }
}

// First empty hook after the loading, popup and tutorial checks in DrawRaceOverlay.
void fn_80005B6C(void) {}

// Ignores the zero passed between fn_80005B6C and fn_8000545C during race overlay drawing.
void fn_80005B70(int unk) {}

// Never draws (see top): OptPaTest() needs a command-line switch. Would draw, up to the event's "pa_sample_request_t"
// time, "%.1f seconds til grab" (time to go), then "Please trigger PA" for 2.0f seconds (DrawPlayerMessageBox).
void DrawPaTestPrompt(void) {
    char buf[32];
    f32 t;
    f32 now;
    if (OptPaTest()) {
        t = GetEvent(GetPhysicsRaceOpts()->event)->node->GetFloat("pa_sample_request_t");
        now = gRaceInfo->time;
        if (now > t) {
            if (now - t < 2.0f) {
                DrawPlayerMessageBox("Please trigger PA", 0);
            }
        } else {
            sprintf(buf, "%.1f seconds til grab", t - now);
            DrawPlayerMessageBox(buf, 0);
        }
    }
}

// Not referenced in the final game; kept for their strings.
static void DrawWaitingForOthers(void) { DrawPlayerMessageBox("Other players are still racing", 0); }

// Unused prompt formatter retained for its string. Puts the button before the action in the caller's buffer.
static void DrawPressPrompt(char* buf, const char* button, const char* action) {
    sprintf(buf, "Press  %s  to  %s", button, action);
}

// Unused replay prompt formatter. Writes the button name into an English prompt in the supplied buffer.
static void DrawReplayPrompt(char* buf, const char* button) { sprintf(buf, "Press %s to view replay", button); }

// Works out the time since the last call from the millisecond clock (not below 0).
void UpdateOverlayFrameTime(void) {
    int now = GetMilliseconds();
    f32 dt = (now - gOverlayLastTime) / 1000.0f;
    gOverlayFrameTime = MaxF(0.0f, dt);
    gOverlayLastTime = now;
}

// Unused name query for the shared race closure screen.
inline const char* ClosureOverlay::GetName(void) { return "ClosureOverlay"; }

// Unused: (see top) nothing calls it; the modes draw their own continue prompt (DrawContinueOverlay). Would draw
// "Continue" near the bottom right while the mode's closure can continue and is not done.
inline void ClosureOverlay::DrawContinue(void) {
    f32 x;
    f32 y;
    if (GetGameMode()->HasClosure() && GetGameMode()->CanContinue() && !IsDone()) {
        x = GetDashScreenRight() - 132.0f;
        y = 95.0f + GetScreenBottom();
        DrawContinueBackground(x - 35.0f, y, kOverlayFullScale);
        DrawFormattedString(0.6f, 0xFFFFFFFF, 0x11, x, y, "Continue");
    }
}

// Returns the completion flag that lets overlay selection leave the closure screen.
inline int ClosureOverlay::IsDone(void) { return done; }

// Unused: (see top) Would show "Your car is impaired" when the race info's car (gRaceInfo->stats) is impaired.
inline void ClosureOverlay::ShowMessage(int player) {
    const char* msg = 0;
    if (gRaceInfo->stats->impaired) {
        msg = "Your car is impaired";
    }
    if (msg) {
        ShowMessageText(msg, player);
    }
}

// Unused name query for the intro selected by event flag 0x200.
inline const char* ArenaIntroOverlay::GetName(void) { return "ArenaIntroOverlay"; }

// Unused name query for the non-arena intro. The four registered event types select the arena intro.
inline const char* IntroOverlay::GetName(void) { return "IntroOverlay"; }

// Unused name query for the results screen. Page selection uses the results state.
inline const char* ResultsOverlay::GetName(void) { return "ResultsOverlay"; }

// Gets the results and popup art sets, loads the results menu layout and calls Reset.
inline ResultsOverlay::ResultsOverlay(void) {
    art = gArtGet("uielems.art");
    popup = gArtGet("popup1.art");
    layout = LoadOverlayLayout("resmenu_lyt.val");
    Reset();
}

// Makes the race overlays: intro (ArenaIntroOverlay: every type has bit 0x200), interlude, pre-race (never), arena,
// replay, a RacingOverlay per player, closure and post-race (never); each player's active overlay is the arena one.
// gResultsOverlay (a kept results overlay) is never set, so a ResultsOverlay is made.
void CreateOverlays(void) {
    int arena = (gRaceInfo->event->type >> 9) & 1;
    int n;
    int i;

    if (arena) {
        gOverlaySet.intro = new ("ArenaIntroOverlay") ArenaIntroOverlay;
    } else {
        gOverlaySet.intro = new ("IntroOverlay") IntroOverlay;
    }
    gOverlaySet.interlude = new ("InterludeOverlay") InterludeOverlay;
    if (HasArenaPreRace()) {
        gOverlaySet.preRace = new ("PreRaceOverlay") ArenaPreRaceOverlay;
    } else {
        gOverlaySet.preRace = 0;
    }
    gOverlaySet.arena = arena ? new ("ArenaOverlay") ArenaOverlay : 0;
    gOverlaySet.replay = new ("ReplayOverlay") ReplayOverlay;
    n = gRaceInfo->numPlayers;
    for (i = 0; i < sizeof(gOverlaySet.players) / sizeof(gOverlaySet.players[0]); i++) {
        gOverlaySet.players[i].next = 0;
        gOverlaySet.players[i].cur = 0;
        if (i < n) {
            gOverlaySet.players[i].racing = new ("RacingOverlay") RacingOverlay(i);
        } else {
            gOverlaySet.players[i].racing = 0;
        }
        gOverlaySet.players[i].active = arena ? gOverlaySet.arena : gOverlaySet.players[i].racing;
    }
    gOverlaySet.closure = new ("ClosureOverlay") ClosureOverlay;
    if (HasArenaPostRace()) {
        gOverlaySet.postRace = new ("PostRaceOverlay") ArenaPostRaceOverlay;
    } else {
        gOverlaySet.postRace = 0;
    }
    if (gResultsOverlay) {
        gResultsOverlay->Attach();
        gOverlaySet.results = gResultsOverlay;
    } else {
        gOverlaySet.results = new ("ResultsOverlay") ResultsOverlay;
    }
    gOverlaySet.extraOverlay = 0;
}

// Notes the choice (restart = the View Replay row, retry = Retry), then, unless a fade is already running, starts the
// fade-out that ends the race. That fade's ResumePhysics replaces this PausePhysics request, so physics runs on under
// it; only when no fade was started does the pause stand.
void EndRaceFromResults(bool restart, bool retry) {
    gResultsChoice.restart = restart;
    gResultsChoice.retry = retry;
    PausePhysics();
    FadeOutAndEndRaceIfIdle();
}

// Every event has the arena overlay and a closure (see top): nothing on the frame it is entered (until Finished()),
// then done = the mode's DrawClosure returned 0. The HUD branch and the ShowMessage branch never run.
void ClosureOverlay::Draw(void) {
    if (!Finished()) {
        if (!HasArenaOverlay()) {
            gOverlaySet.players[gRaceInfo->player].active->Draw();
        }
    } else if (HasArenaOverlay() && GetGameMode()->HasClosure()) {
        done = GetGameMode()->DrawClosure(gRaceInfo->player) == 0;
    } else {
        done = 1;
        ShowMessage(gRaceInfo->player);
    }
}

// Once finished, with an arena overlay, lets the game mode draw the player's closure.
void ClosureOverlay::DrawPlayer(int player) {
    if (Finished() && HasArenaOverlay()) {
        GetGameMode()->DrawPlayerClosure(player);
    }
}

// All four arena masters return 1 from DrawIntro, so this wrapper skips its own UpdateDashHelper call.
void ArenaIntroOverlay::Draw(void) {
    if (!DrawArenaIntro(gRaceInfo->player) && gRaceInfo->numViews == gRaceInfo->numPlayers) {
        UpdateDashHelper();
    }
}

// Unused: (see top) Would clear flags 0x87 and 0x600 of the race info and draw the player's active overlay.
void IntroOverlay::Draw(void) {
    gRaceInfoData.flags &= ~0x87;
    gRaceInfoData.flags &= ~0x600;
    gOverlaySet.players[gRaceInfo->player].active->Draw();
}

// Unused: (see top) Would forward the key event to the player's active overlay and return its result.
int IntroOverlay::HandleKey(int player, u32 type, int key) {
    return gOverlaySet.players[player].active->HandleKey(player, type, key);
}

// Unused interlude draw path. Would update the timed message if physics flag 0x4000 selected this overlay.
void InterludeOverlay::Draw(void) { UpdateInterludeMessage(); }

// Sets the viewports from the player count, draws the current player's racing overlay, then draws the arena overlay.
void ArenaOverlay::Draw(void) {
    int player = gRaceInfo->player;
    SetScreenViewports(gRaceInfo->numPlayers);
    gOverlaySet.players[player].racing->Draw();
    DrawArenaOverlay(player);
}

// With flag 4 set the racing overlay would get the first chance at a key, but no mode's overlay flags have 4. So
// type-1000 events go to HandleMasterKey (the tutorial, then the mode); others return 0.
int ArenaOverlay::HandleKey(int player, u32 type, int key) {
    if ((gRaceInfo->flags & 4) && gOverlaySet.players[player].racing->HandleKey(player, type, key)) {
        return 1;
    }
    if (type == 1000) {
        return HandleMasterKey(player, key);
    }
    return 0;
}

// When the wanted page (state) has changed, shows it and notes the start time. Flushes the dash drawing, then draws
// the page: the menu, the records (DrawAwards), or the times (never opens: see top).
void ResultsOverlay::Draw(void) {
    if (shown != state) {
        shown = state;
        start = GetTime();
    }
    FlushDashDrawing();
    switch (state) {
    case kPageMenu:
        DrawMenu();
        break;
    case kPageSecond:
        DrawAwards();
        break;
    case kPageTimes:
        if (!DrawArenaTimesPage()) {
            DrawTimes();
        }
        break;
    }
}

// Moves the selection by dir, keeping it from 0 to 2.
void ResultsOverlay::MoveSelection(int dir) {
    selection += dir;
    if (selection < 0) {
        selection = 0;
    }
    if (selection >= 3) {
        selection = 2;
    }
}

// Handles key events of type 1000 and returns 1 for a used 'X'. On the menu 'X' takes the row (EndRaceFromResults:
// replay for row 2, retry for row 1) and plays the accept sound; Up and Down move the selection with a pulse and the
// press sound. 'X' on the records page goes to the menu once IsAwardRecordAnimationDone(); the times page never opens.
int ResultsOverlay::HandleMenuKey(int player, u32 type, int key) {
    int handled = 0;
    int i;
    if (type == 1000) {
        u16 k = key;
        switch (state) {
        case kPageMenu:
            if (k == 'X') {
                EndRaceFromResults(selection == 2, selection == 1);
                PlayDashAcceptSound();
                handled = 1;
            } else if (k == kKeyUp || k == kKeyDown) {
                MoveSelection(k == kKeyUp ? -1 : 1);
                for (i = 0; i < 3; i++) {
                    if (selection == 2) {
                        AreRivalsEnabled();
                    }
                }
                UpdateUIPulse(1);
                PlayDashPressSound();
            }
            break;
        case kPageSecond:
            if (k == 'X' && IsAwardRecordAnimationDone()) {
                state = kPageMenu;
                handled = 1;
            }
            break;
        case kPageTimes:
            if (k == 'X') {
                state = kPageSecond;
                handled = 1;
            }
            break;
        }
    }
    return handled;
}

// Clamps the overlay slide fraction to the range from zero to one.
static inline f32 Clamp01(f32 x) {
    return Clamp(x, 0.0f, kOverlayFullScale);
}

// Returns a menu x offset that stays at 700 until the delay, slides to zero over 0.25 seconds and stays there.
static inline f32 SlideIn(f32 t, f32 delay) {
    const f32 fraction = Clamp01((t - delay) / kOverlaySlideDuration);
    return kOverlayOffscreen + fraction * kOverlaySlideDistance;
}

namespace {
const f32 kOverlayFullScale = 1;
const OverlayConstant kOverlayKioskLabelScale = {1.2f};
const f32 kOverlayNoTime = -1;
} // namespace

// Draws the results menu page: a half-black backdrop and back_art, then the continue, restart and replay rows sliding
// in from the right one after another, each with its menu_artset button; the selected row pulses with a larger glowing
// copy. Ends with DrawContinueOverlay.
void ResultsOverlay::DrawMenu(void) {
    OverlayMenuRow* item;
    u32 i;
    f32 elapsed;
    bool selected;
    int frame;
    TextElem text;
    GartElem button;
    u8 alpha;
    f32 pulse;

    AreRivalsEnabled();
    GetCenterX();
    GetScreenCenterY();
    int layer = 2;
    f32 z = layer;
    DrawDashSolidRect(0x7F000000, kOverlayBackdropLeft, kOverlayBackdropTop,
                 kOverlayBackdropWidth, kOverlayBackdropHeight);
    if (layout) {
        DrawLayoutArtByName(layout, "back_art", "back_artset", 0);
    }
    sin(kOverlayPulseFrequency * (kOverlaySecondsPerMillisecond * GetMilliseconds()));
    if (layout) {
        elapsed = kOverlaySecondsPerMillisecond * (GetTime() - start);
        if (elapsed < kOverlayStartSoundThreshold) {
            UpdateUIPulse(1);
        }
        OverlayMenuRow items[3] = {
            {0, 0.0f, "continue_text", "continue_button"},
            {1, 0.0f, "restart_text", "restart_button"},
            {2, 0.0f, "replay_text", "replay_button"},
        };
        items[0].x = SlideIn(elapsed, 0.0f);
        items[1].x = SlideIn(elapsed, kOverlayRestartDelay);
        items[2].x = SlideIn(elapsed, kOverlayReplayDelay);
        // Apply each row's slide to both copies. Only the selected button gets a second pass behind its label.
        for (i = 0, item = items; i < 3; i++, item++) {
            if (item->index == 2) {
                AreRivalsEnabled();
            }
            text = *layout->Find(item->text);
            text.pos.x += item->x;
            selected = selection == item->index;
            alpha = 0xFF;
            pulse = 0.0f;
            if (selected) {
                GetUIPulseGlow(&alpha, &pulse, &text.color, 1);
            }
            frame = selected ? 1 : 2;
            button = *layout->FindGart(item->button);
            button.pos.x += item->x;
            DrawLayoutArtPart(layout, &button, "menu_artset", frame);
            if (selected) {
                button.pos.x -= 0.5f * button.w * pulse;
                button.pos.y -= 0.5f * button.h * pulse;
                button.w *= kOverlayFullScale + pulse;
                button.h *= kOverlayFullScale + pulse;
                button.color = ARGB(alpha, button.color >> 16, button.color >> 8, button.color);
                DrawLayoutArtPart(layout, &button, "menu_artset", 1);
            }
            DrawTextElemDefault(&text);
        }
        DrawContinueOverlay();
    }
}

namespace {
// DrawMenu's half-black backdrop: left, top, width and height.
const f32 kOverlayBackdropLeft = -428;
const f32 kOverlayBackdropTop = 241;
const f32 kOverlayBackdropWidth = 855;
const f32 kOverlayBackdropHeight = 482;
const f32 kOverlayPulseFrequency = 4;
const f32 kOverlaySecondsPerMillisecond = 0.001f;
const f32 kOverlaySlideDuration = 0.25f;
} // namespace

namespace {
const f32 kOverlayStartSoundThreshold = 0.2f;
const f32 kOverlayOffscreen = 700;
const f32 kOverlaySlideDistance = -700;
const f32 kOverlayRestartDelay = 0.05f;
const f32 kOverlayReplayDelay = 0.1f;
} // namespace

// Unused: (see top) the times page never opens; and no code sets DState flags 1 or 2, so the score and time never
// show. Would draw a row per car in race order, 54 apart from GetDashScreenTop() - 24: sprite 0 of art, the score
// (flag 1), the time as seconds:hundredths or "--:--" (flag 2) or else the place with its suffix, the driver's name.
void ResultsOverlay::DrawTimes(void) {
    f32 x0 = GetScreenLeft();
    f32 y0 = GetDashScreenTop() - 24.0f;
    char place[16];
    f32 x;
    f32 y;
    int i;
    CarInfo* r;
    char buf[8];
    f32 t;

    for (i = 0; i < GetRealCarSlotCount(); i++) {
        r = GetCarInfoByOrder(i);
        x = x0;
        y = y0 - 54.0f * i;
        DrawSpriteWithSize(art, 0, x, y - 21.6f, 200.0f, 27.0f);
        x += 54.0f;
        if (r->params.flags & 1) {
            DrawFormattedString(1.5f, 0xFFFFFF00, 0x41, x, y - 21.6f - 27.0f, "%d", r->params.score);
            x += 85.0f;
        } else if (r->params.flags & 2) {
            t = r->params.time;
            if (t < 0.0f) {
                SafeSprintf(buf, sizeof(buf), "--:--");
            } else {
                int sec = t;
                SafeSprintf(buf, sizeof(buf), "%d:%02d", sec, (int)(100.0f * t) - sec * 100);
            }
            DrawFormattedString(1.5f, 0xFFFFFF00, 0x41, x, y - 21.6f - 27.0f, "%s", buf);
            x += 135.0f;
        } else {
            DrawFormattedString(1.5f, 0xFFFFFF00, 0x41, x, y - 21.6f - 27.0f, "%s", FormatIntegerWithSuffix(i + 1,
                                place));
            x += 85.0f;
        }
        DrawFormattedString(kOverlayFullScale, 0xFFFFFF00, 0x21, x, y - 21.6f - 27.0f, "%s", r->setup.driverName);
    }
}

// Unused: (see top) no KioskDeadDriverOverlay is made. Would draw "Press <reset button> to RESET" on race flag 0x10.
void KioskDeadDriverOverlay::Draw(void) {
    char buf[0x48];
    if (gRaceInfo->truck->raceFlags & 0x10) {
        sprintf(buf, "Press %s to RESET", gResetButtonName);
        DrawColoredTextWithShadow(kOverlayKioskLabelScale.value, 0xFFFFFFFF, 0x14, 0.0f, 125.0f, "%s", buf);
    }
}


// Load the camera moves for the loading screen, then enable checks for held keyboard keys. On Wii
// the game never records a held key. Load the dashboard artwork and fonts (uifnt_o.gtx for regular
// text and bigtext.gtx for large text). Create the dashboard sound player and prepare the race details
// and player views. Load the standard overlays and the current mode's overlays, then reset the race
// display for the start of play.
void InitRaceOverlays(void) {
    LoadTipsSequence();
    EnableKeyboardBindings();
    ResetFrameTimes();
    LoadDashFonts("uifnt_o.gtx");
    LoadDashboardAssets();
    CreateDashSoundPlayer();
    gRaceInfoData.event = GetWorldRaceOpts();
    gRaceInfoData.numPlayers = LeagueGetPlayerCount();
    gDashboardVolumeHandle = AllocateVolumeHandle("dashboard");
    GetOrSetOptionFloat(4, "effects_volume", &gOverlayEffectsVolume);
    InitRaceInfo();
    CreateOverlays();
    SetScreenViewports(gRaceInfo->numPlayers);
    InitOverlays();
    GetGameMode()->LoadOverlays();
    ResetRaceOverlays();
}

// Unloads the game mode's overlays, shuts the overlays down and deletes every race overlay (a kept gResultsOverlay is
// only detached), clears gOverlaySet, then frees the dashboard volume handle, dash helper, dash sound player and dash
// text and calls LoadingStopForOverlays.
void ShutdownRaceOverlays(void) {
    int i;
    GetGameMode()->UnloadOverlays();
    ShutdownOverlays();
    for (i = 0; i < gRaceInfo->numPlayers; i++) {
        delete gOverlaySet.players[i].racing;
    }
    delete gOverlaySet.intro;
    if (gOverlaySet.interlude) {
        delete gOverlaySet.interlude;
        gOverlaySet.interlude = 0;
    }
    if (gOverlaySet.preRace) {
        delete gOverlaySet.preRace;
        gOverlaySet.preRace = 0;
    }
    if (gResultsOverlay) {
        gResultsOverlay->Detach();
    } else {
        delete gOverlaySet.results;
    }
    delete gOverlaySet.replay;
    if (gOverlaySet.arena) {
        delete gOverlaySet.arena;
    }
    delete gOverlaySet.closure;
    if (gOverlaySet.postRace) {
        delete gOverlaySet.postRace;
        gOverlaySet.postRace = 0;
    }
    if (gOverlaySet.extraOverlay) {
        delete gOverlaySet.extraOverlay;
    }
    memset(&gOverlaySet, 0, sizeof(gOverlaySet));
    FreeVolumeHandle(&gDashboardVolumeHandle);
    FreeDashHelper();
    DeleteDashSoundPlayer();
    FreeDashText();
    EnableKeyboardBindings();
    LoadingStopForOverlays();
}

// Sets the dashboard volume to 1 and resets the intro, results, closure, arena, post- and pre-race overlays and each
// player's racing overlay (clearing their next overlay), then calls ResetOverlays, clears the dash drawing and redoes
// InitRaceInfo.
void ResetRaceOverlays(void) {
    int i;
    SetVolumeClamped(gDashboardVolumeHandle, kOverlayFullScale);
    gOverlaySet.intro->Reset();
    gOverlaySet.results->Reset();
    gOverlaySet.closure->Reset();
    if (gOverlaySet.arena) {
        gOverlaySet.arena->Reset();
    }
    if (gOverlaySet.postRace) {
        gOverlaySet.postRace->Reset();
    }
    if (gOverlaySet.preRace) {
        gOverlaySet.preRace->Reset();
    }
    for (i = 0; i < gRaceInfo->numPlayers; i++) {
        gOverlaySet.players[i].racing->Reset();
        gOverlaySet.players[i].next = 0;
    }
    ResetOverlays();
    ClearDashDrawing();
    InitRaceInfo();
}

// Resets the race overlays and records the current millisecond reading as the last overlay time.
void ResetOverlaysForReplay(void) {
    ResetRaceOverlays();
    gOverlayLastTime = GetMilliseconds();
}

// Puts the progress, world time and view count in the race info and sets the fixed ResetTransformMatrix camera (z -365)
// with a 1.4396 fov (0.826 above 2 views); draws the chosen overlays unless the loading screen, a popup or the tutorial
// draws, then the stick debug and PA test prompt (neither draws), the UI hook (empty) and the loading fade.
void DrawRaceOverlay(void) {
    ValMatrix cam;
    gRaceInfoData.info = GetRaceProgress();
    gRaceInfoData.time = GetWorldTime();
    gRaceInfoData.numViews = GetViewCount();
    ResetTransformMatrix(&cam);
    SetRenderCamera(&cam);
    f32 wide = 1.4396f;
    f32 narrow = 0.82625633f;
    SetupCameraProjection(kOverlayFullScale, 1000.0f, gRaceInfoData.numViews > 2 ? narrow : wide);
    ChooseOverlays();
    UpdateTutorialCamera();
    if (!LoadingDraw() && !DrawPopup() && !DrawTutorial()) {
        DrawOverlays();
    }
    fn_80005B6C();
    fn_80005B70(0);
    fn_8000545C();
    fn_80005460();
    if (GetControllerConfig() == 3) {
        DrawStickDebug();
    }
    DrawPaTestPrompt();
    FlushDashDrawing();
    DrawOverlayUiHook();
    LoadingFadeOut();
}

// Sets a ResetTransformMatrix camera and projection, points gRaceInfoData at player 0 and view 0's car (view, racer,
// truck, stats) and the world time, then draws gOverlaySet.replay and the UI hook and flushes the dash drawing.
void DrawReplayOverlay(int) {
    ValMatrix cam;
    UpdateOverlayFrameTime();
    ResetTransformMatrix(&cam);
    SetRenderCamera(&cam);
    SetupCameraProjection(kOverlayFullScale, 1000.0f, DegToRad(kDefaultFovDeg));
    gRaceInfoData.player = 0;
    gRaceInfoData.view = GetViewCar(0);
    gRaceInfoData.racer = GetCarInfo(gRaceInfo->view);
    gRaceInfoData.truck = gRaceInfo->racer->draw;
    gRaceInfoData.stats = &gRaceInfo->racer->params;
    gRaceInfoData.time = GetWorldTime();
    gOverlaySet.replay->Draw();
    DrawOverlayUiHook();
    FlushDashDrawing();
    ResetTevAlpha();
}

// Puts the results overlay on its menu page, sets its selection to 0, 1 or 2 (any other value leaves it as it was),
// draws the menu and flushes the dash drawing.
void DrawReplayResultsMenu(int selection) {
    ResultsOverlay* results;
    UpdateOverlayFrameTime();
    results = (ResultsOverlay*)gOverlaySet.results;
    results->SetState(ResultsOverlay::kPageMenu);
    switch (selection) {
    case 0:
        results->selection = 0;
        break;
    case 1:
        results->selection = 1;
        break;
    case 2:
        results->selection = 2;
        break;
    }
    results->DrawMenu();
    FlushDashDrawing();
}

// Unused game mode 5 draw callback. Clears the queued rectangles and in-game text.
void DrawClearDashMode(void) { ClearDashDrawing(); }

// Tests for active results and the restart flag, which menu choice 2 uses to request replay.
int IsReplayChosen(void) { return gResultsChoice.active && gResultsChoice.restart; }

// Tests for active results and the retry flag set by choice 1, the restart menu item.
int IsRetryChosen(void) { return gResultsChoice.active && gResultsChoice.retry; }


// Offers the key to the loading screen, then the popup, then (as type 1000) the next overlay of the player whose
// controller sent it; returns whether one of them took it.
int HandleRaceOverlayKey(int key) {
    if (LoadingHandleKey(key)) {
        return 1;
    }
    if (HandlePopupInput(key)) {
        return 1;
    }
    return SendOverlayKey(FindDriverIndex(GetLastKeyChannel()), 1000, key);
}

// Gives the key to the player's next overlay, if it has one.
int SendOverlayKey(int player, u32 type, int key) {
    GameOverlay* overlay = gOverlaySet.players[player].next;
    if (overlay) {
        return overlay->HandleKey(player, type, key);
    }
    return 0;
}

// Allows the escape menu only if the player's next overlay differs from the closure, post-race and results pointers.
int PlayerOverlayAllowsEscapeMenu(int player) {
    GameOverlay* overlay = gOverlaySet.players[player].next;
    return overlay != gOverlaySet.closure && overlay != gOverlaySet.postRace && overlay != gOverlaySet.results;
}

// Notes the player's finish time (and the end time when every player is finished) and starts the return to the car
// camera.
inline void ClosureOverlay::Enter(void) {
    times[gRaceInfo->player] = gRaceInfo->time;
    if (AreAllPlayersFinished()) {
        endTime = gRaceInfo->time;
    }
    StartReturnToCarCam(gRaceInfo->player);
}

// Unless the truck has race flag 0x20, sets racing camera 0x20 for the player.
inline void ClosureOverlay::ChooseCamera(void) {
    if (!(gRaceInfo->truck->raceFlags & 0x20)) {
        SetRacingCamera(0x20, gRaceInfo->player);
    }
}

// Accepts type-1000 key events only from player 0 and forwards them
// to HandleMasterKey.
inline int ClosureOverlay::HandleKey(int player, u32 type, int key) {
    if (player != 0) {
        return 0;
    }
    if (type == 1000) {
        return HandleMasterKey(player, key);
    }
    return 0;
}

// Adds no cleanup when race shutdown deletes the arena intro through the shared intro pointer.
inline ArenaIntroOverlay::~ArenaIntroOverlay(void) {}

// Requests a full-screen arena intro so the main draw runs for view zero alone.
inline int ArenaIntroOverlay::IsFullScreen(void) { return 1; }

// Deletes the layout if present and calls gArtForget for both the popup and the results art.
inline ResultsOverlay::~ResultsOverlay(void) {
    if (layout) {
        delete layout;
    }
    gArtForget(popup);
    gArtForget(art);
}

// Resets and picks the first page: the menu with more than one player, else the records page for the four event types
// (else the times; never). selection is 1 (Retry) without an earned grade, else 0 (Next); gResultsChoice.active is 1.
inline void ResultsOverlay::Enter(void) {
    u32 id;
    Reset();
    id = GetWorldRaceOpts()->type;
    if (gRaceInfo->numPlayers > 1) {
        state = kPageMenu;
    } else if (id == kEventExcite || id == kEventFreestyle || id == kEventCrush || id == kEventZone) {
        state = kPageSecond;
    } else {
        state = kPageTimes;
    }
    shown = kPageNone;
    selection = 0;
    if (!HasEarnedGrade()) {
        selection = 1;
    }
    gResultsChoice.active = 1;
}

// Requests a full-screen results page with one main draw even in split screen.
inline int ResultsOverlay::IsFullScreen(void) { return 1; }

// Queues camera mode 0x20 for all four camera slots while results are selected.
inline void ResultsOverlay::ChooseCamera(void) { SetRacingCamera(0x20, -1); }

// Returns zero for any player except player zero. For player zero, returns the result of HandleMenuKey.
inline int ResultsOverlay::HandleKey(int player, u32 type, int key) {
    if (player != 0) {
        return 0;
    }
    return HandleMenuKey(player, type, key);
}

// For events of type flag 0x200, draws the arena replay overlay.
inline void ReplayOverlay::Draw(void) {
    if (gRaceInfo->event->type & 0x200) {
        DrawArenaReplayOverlay(gRaceInfo->player);
    }
}

// Unused name query for the arena screen shared by the racing players.
inline const char* ArenaOverlay::GetName(void) { return "ArenaOverlay"; }

// Unused kiosk overlay camera hook. Leaves the pending camera choice unchanged.
inline void KioskDeadDriverOverlay::ChooseCamera(void) {}

// Unused name query for the kiosk driver overlay, which has no instance.
inline const char* KioskDeadDriverOverlay::GetName(void) { return "KioskDeadDriverOverlay"; }

// Unused name query for the allocated interlude screen. Selection tests physics flags instead.
inline const char* InterludeOverlay::GetName(void) { return "InterludeOverlay"; }

// Unused pre-race overlay. Would set done outside long intro mode and clear the intro drawing completion flag.
inline void ArenaPreRaceOverlay::Reset(void) {
    done = !IsLongIntroMode();
    intro_draw_finished = 0;
}

// Unused pre-race camera hook. Would queue mode 0xB for all four camera slots.
inline void ArenaPreRaceOverlay::ChooseCamera(void) { SetRacingCamera(0xB, -1); }

// Unused pre-race wait test. Returns done, separate from the intro drawing flag.
inline int ArenaPreRaceOverlay::IsDone(void) { return done; }

// Unused pre-race overlay. DrawArenaPreRace returns zero, so Draw would set only the unread intro_draw_finished.
inline void ArenaPreRaceOverlay::Draw(void) {
    if (!DrawArenaPreRace()) {
        intro_draw_finished = 1;
    }
}

// For type 1000, returns HandleMasterKey's result for this player and key. Returns zero for other types.
inline int ArenaPreRaceOverlay::HandleKey(int player, u32 type, int key) {
    if (type == 1000) {
        return HandleMasterKey(player, key);
    }
    return 0;
}

// Unused name query for the pre-race wait screen. No game mode requests it.
inline const char* ArenaPreRaceOverlay::GetName(void) { return "ArenaPreRaceOverlay"; }

// Unused post-race reset. Clears the completion flag before another wait.
inline void ArenaPostRaceOverlay::Reset(void) { done = 0; }

// Unused post-race wait test. Returns the flag set when DrawArenaPostRace returns zero.
inline int ArenaPostRaceOverlay::IsDone(void) { return done; }

// Unused post-race camera hook. Would queue mode 0xB for all four camera slots.
inline void ArenaPostRaceOverlay::ChooseCamera(void) { SetRacingCamera(0xB, -1); }

// Unused post-race overlay. DrawArenaPostRace returns zero, so Draw would set done.
inline void ArenaPostRaceOverlay::Draw(void) {
    if (!DrawArenaPostRace()) {
        done = 1;
    }
}

// For type 1000, returns HandleMasterKey's result for this player and key. Returns zero for other types.
inline int ArenaPostRaceOverlay::HandleKey(int player, u32 type, int key) {
    if (type == 1000) {
        return HandleMasterKey(player, key);
    }
    return 0;
}

// Unused name query for the post-race wait screen. No game mode requests it.
inline const char* ArenaPostRaceOverlay::GetName(void) { return "ArenaPostRaceOverlay"; }
