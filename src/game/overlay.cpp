// Race flow screens (0x800053CC-0x80007D94): the per-player "overlay" state machine that picks
// which screen each viewport shows (intro, pre-race, racing, closure, post-race, results...),
// creates and destroys those screens, and drives the per-frame draw and key routing. Class names
// come from the screens' GetName strings; the file and function names are guesses.
// Screens include IntroOverlay, ClosureOverlay and ResultsOverlay.
// Talks to: gameloop, amaster (race rules), racing, stdoverlay, dashhelper, ovlayout, loading.
//
// CodeWarrior emits an inline function right after the first function that references it (in
// reverse order of first reference), and defers the rest to the end of the unit; the order of the
// definitions below follows from that.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "game/common.h"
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

void* operator new(size_t size, const char* tag);

// Two AI tuning constants defined here (first in this unit's .sdata2) and read by aidriver.
extern const f32 lbl_80560108 = 4.0f;
extern const f32 lbl_8056010C = 4.0f;

struct RacerState {
    u8 pad0[0x30];
    s32 state;  // offset 0x30
    u8 done;    // offset 0x34
};

// Saves the viewport and sets a new one; the destructor restores it (mrender.cpp).
#include "game/viewport.h"

#include "game/gameoverlay.h"
#include "game/mathutil.h"

#include "game/racingoverlay.h"
#include "game/eventtype.h"
#include "game/keycode.h"

struct FrameTimes {
    f32 values[128];  // offset 0x0
    s32 unk200;       // offset 0x200
    s32 unk204;       // offset 0x204
    s32 unk208;       // offset 0x208
};

struct RetryFlags {
    u8 restart;  // offset 0x0
    u8 active;   // offset 0x1
    u8 retry;    // offset 0x2
};

extern "C" {
int ReadJoyStatus(JoyStatus* out, int unk);
void QueueColoredRectangle(f32 x, f32 y, f32 w, f32 h, u32 color);
int GetPhysicsMode(void);
int GetHumanPlayerCount(void);
int GetMilliseconds(void);
int GetViewTargetCar(int player);
RacerState* GetCarInfoByIndex(int index);
int IsCarRacing(int index);
int GetViewCar(int player);
CarInfo* GetCarInfo(int index);
u32 GetArenaOverlayFlags(int player);
extern u8 lbl_8055F024;
void fn_80230DA0(void);
int GetPhysicsFlags(void);
int GetViewCount(void);
void ClearDashRows(void);
extern s32 gScreenWidth;
extern s32 gScreenHeight;
void GetViewRect(int* x, int* y, int* w, int* h, int player);
int GetRaceState(void);
}  // extern "C"
void IsEscapeMenuActive(void);
extern "C" {
void DrawPlayerDashRows(int player);
void FlushDashDrawing(void);
void DrawPlayerNameBox(const char* text, int unk);
int HasArenaPreRace(void);
void StartPhysicsMode(int a, int b);
int HasArenaPostRace(void);
ILayout* LoadOverlayLayout(const char* name);
void PausePhysics(void);
void FadeOutAndEndRaceIfIdle(void);
GameUI* GetGameMode(void);
void ShowMessageText(const char* text, int player);
int DrawArenaIntro(int player);
void UpdateDashHelper(void);
void UpdateInterludeMessage(void);
void SetScreenViewports(int numPlayers);
void DrawArenaOverlay(int player);
int HandleMasterKey(int player, u16 key);
void DrawAwards(void);
int DrawArenaTimesPage(void);
void PlayDashSounds(void);
void AreRivalsEnabled(void);
void UpdateUIPulse(int unk);
void PlayNextSound(void);
int IsAwardRecordAnimationDone(void);
f32 GetCenterX(void);
f32 GetScreenCenterY(void);
void DrawDashSolidRect(u32 color, f32 x, f32 y, f32 w, f32 h);
void DrawLayoutArtByName(ILayout* layout, const char* name, const char* set, int index);
void GetUIPulseGlow(u8* alpha, f32* scale, u32* color, int unk);
void DrawLayoutArtPart(ILayout* layout, GartElem* item, const char* set, int index);
void DrawTextElemDefault(TextElem* item);
}  // extern "C"
void DrawContinueOverlay(void);
extern "C" {
f32 GetScreenLeft(void);
f32 GetDashScreenTop(void);
CarInfo* GetCarInfoByOrder(int index);
void DrawFormattedString(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...);
int SafeSprintf(char* buf, int size, const char* fmt, ...);
const char* FormatIntegerWithSuffix(int place, char* buf);
void DrawColoredTextWithShadow(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...);
void EnableKeyboardBindings(void);
void LoadDashFonts(const char* name);
void LoadDashboardAssets(void);
void CreateDashSoundPlayer(void);
int LeagueGetPlayerCount(void);
void* AllocateVolumeHandle(const char* name);
void GetOrSetOptionFloat(int unk, const char* name, f32* value);
}  // extern "C"
void InitOverlays(void);
extern "C" {
}  // extern "C"
void ShutdownOverlays(void);
extern "C" {
void FreeVolumeHandle(void** p);
void FreeDashHelper(void);
void DeleteDashSoundPlayer(void);
void FreeDashText(void);
void SetVolumeClamped(void* p, f32 value);
}  // extern "C"
void ResetOverlays(void);
extern "C" {
void ClearDashDrawing(void);
f32 GetWorldTime(void);
void ResetTransformMatrix(PlainValMatrix* cam);
void SetRenderCamera(PlainValMatrix* cam);
void SetupCameraProjection(f32 a, f32 b, f32 c);
void UpdateTutorialCamera(void);
int DrawPopup(void);
int DrawTutorial(void);
int GetControllerConfig(void);
void ResetTevAlpha(void);
int HandlePopupInput(int key);
int GetLastKeyChannel(void);
int FindDriverIndex(int unk);
void StartReturnToCarCam(int player);
}  // extern "C"
void SetRacingCamera(long, int);
extern "C" {
f32 GetDashScreenRight(void);
f32 GetScreenBottom(void);
void DrawContinueBackground(f32 x, f32 y, f32 scale);
void DrawArenaReplayOverlay(int player);
int DrawArenaPreRace(void);
int DrawArenaPostRace(void);
int HasEarnedGrade(void);
}
int OptPaTest(void);
void LoadTipsSequence(void);
void LoadingStop2(void);
int LoadingDraw(void);
int LoadingHandleKey(int key);
void LoadingFadeOut(void);

extern RaceInfo* gRaceInfo;
extern RetryFlags gResultsChoice;
extern s32 gOverlayLastTime;

static inline int IsLongIntroMode(void) { return GetPhysicsMode() == kPhysModeLongIntro; }

int IsReplayScreenActive(void);
static inline int GetTime(void) { return IsReplayScreenActive() ? gOverlayLastTime : GetMilliseconds(); }

// The closure screen's base: adds the "done" query and the continue prompt. Neither is defined
// anywhere, so the original link left their vtable slots null.
class EndOverlay : public GameOverlay {
public:
    EndOverlay(void) {}
    virtual int IsDone(void) = 0;         // 0x38
    virtual void DrawContinue(void) = 0;  // 0x3C
};

namespace {
struct OverlayConstant { f32 value; };

extern const OverlayConstant kOverlayFullScale;
extern const OverlayConstant kOverlayKioskLabelScale;
extern const OverlayConstant kOverlayNoTime;
extern const OverlayConstant kOverlayStartSoundThreshold;
extern const OverlayConstant kOverlayOffscreen;
extern const OverlayConstant kOverlaySlideDistance;
extern const OverlayConstant kOverlayRestartDelay;
extern const OverlayConstant kOverlayReplayDelay;
extern const OverlayConstant kOverlayBackdropLeft;
extern const OverlayConstant kOverlayBackdropTop;
extern const OverlayConstant kOverlayBackdropWidth;
extern const OverlayConstant kOverlayBackdropHeight;
extern const OverlayConstant kOverlayPulseFrequency;
extern const OverlayConstant kOverlaySecondsPerMillisecond;
extern const OverlayConstant kOverlaySlideDuration;
} // namespace

class ClosureOverlay : public EndOverlay {
public:
    ClosureOverlay(void) { Reset(); }
    virtual void Enter(void);
    virtual void Reset(void) {
        done = 0;
        for (int i = 0; i < 4; i++) {
            times[i] = kOverlayNoTime.value;
        }
        endTime = kOverlayNoTime.value;
    }
    virtual void ChooseCamera(void);
    virtual void Draw(void);
    virtual void DrawPlayer(int player);
    virtual int HandleKey(int player, u32 type, int key);
    virtual void DrawContinue(void);
    virtual int IsDone(void);
    virtual const char* GetName(void);

    int Finished(void) {
        f32 t = times[gRaceInfo->player];
        int finished = 0;
        if (t >= 0.0f && gRaceInfo->time - t > 0.0f) {
            finished = 1;
        }
        return finished;
    }
    void ShowMessage(int player);

    f32 times[4];  // offset 0x4
    bool done;     // offset 0x14
    f32 endTime;   // offset 0x18
};

class ArenaIntroOverlay : public GameOverlay {
public:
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
    s32 index;           // offset 0x0
    f32 x;               // offset 0x4
    const char* text;    // offset 0x8
    const char* button;  // offset 0xC
};

class ResultsOverlay : public GameOverlay {
public:
    // Which page is up: the times, the second page (DrawAwards), the menu. Names are guesses.
    enum Page { kPageNone, kPageTimes, kPageSecond, kPageMenu };
    ResultsOverlay(void);
    virtual ~ResultsOverlay(void);
    virtual void Enter(void);
    virtual void Reset(void) {
        gResultsChoice.active = 0;
        shown = kPageNone;
    }
    virtual void Draw(void);
    virtual int IsFullScreen(void);
    virtual void ChooseCamera(void);
    virtual int HandleKey(int player, u32 type, int key);
    virtual const char* GetName(void);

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
    s32 start;       // offset 0xC
    s32 selection;   // offset 0x10
    gArtSet* art;         // offset 0x14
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
    ArenaPreRaceOverlay(void) {
        unk4 = 0;
        unk5 = 0;
        StartPhysicsMode(0x1000, 0);
    }
    virtual void Reset(void);
    virtual void ChooseCamera(void);
    virtual int IsDone(void);
    virtual void Draw(void);
    virtual int HandleKey(int player, u32 type, int key);
    virtual const char* GetName(void);

    bool unk4;  // offset 0x4
    bool unk5;  // offset 0x5
};

class ArenaPostRaceOverlay : public GameOverlay {
public:
    ArenaPostRaceOverlay(void) { unk4 = 0; }
    virtual void Reset(void);
    virtual int IsDone(void);
    virtual void ChooseCamera(void);
    virtual void Draw(void);
    virtual int HandleKey(int player, u32 type, int key);
    virtual const char* GetName(void);

    u8 unk4;  // offset 0x4
};

struct PlayerOverlays {
    GameOverlay* next;    // offset 0x0
    GameOverlay* cur;     // offset 0x4
    GameOverlay* racing;  // offset 0x8
    GameOverlay* active;  // offset 0xC
};

struct Overlays {
    GameOverlay* interlude;          // offset 0x0
    WaitOverlay* preRace;            // offset 0x4
    WaitOverlay* postRace;           // offset 0x8
    GameOverlay* intro;              // offset 0xC
    PlayerOverlays players[4];       // offset 0x10
    GameOverlay* arena;              // offset 0x50
    GameOverlay* replay;             // offset 0x54
    EndOverlay* closure;             // offset 0x58
    GameOverlay* results;            // offset 0x5C
    GameOverlay* unk60;              // offset 0x60
};

const char* gResetButtonName = "the  A  Button";
static const char* GetClassicButtonName(void) { return "the  Square  button"; }
f32 gOverlayEffectsVolume = 1.0f;


RetryFlags gResultsChoice;
GameOverlay* gResultsOverlay;
s32 gOverlayLastTime;
f32 gOverlayFrameTime;

FrameTimes gFrameTimes;
RaceInfo gRaceInfoData;

Overlays gOverlaySet;
static inline RaceInfo* GetRaceInfo(void) { return &gRaceInfoData; }
RaceInfo* gRaceInfo = GetRaceInfo();
void* gDashboardVolumeHandle;

// Keep the Y-square accumulator identity through the X-first sum.
// Helper name and original operation boundary unproven.
#pragma push
#pragma opt_lifetimes off
static inline void DrawMeasuredStickDot(f32 rawX, f32 rawY, f32 x, f32 y, f32 size) {
    f32 xx = rawX * rawX;
    f32 mag = rawY * rawY;
    mag = xx + mag;
    f32 len = sqrt(mag);
    QueueColoredRectangle(x, y, size, size, 0x800000FF);
}

static void DrawStickDebug(void) {
    JoyStatus v;
    f32 r;
    f32 x;
    f32 y;
    if (ReadJoyStatus(&v, 0)) {
        r = 10.0f;
        x = 300.0f * v.x;
        y = 200.0f * v.y;
        DrawMeasuredStickDot(v.x, v.y, x, y, r);
    }
}

#pragma pop

static void fn_8000545C(void) {}

static void fn_80005460(void) {}

void InitRaceInfo(void) {
    gRaceInfoData.mode = GetPhysicsMode();
    gRaceInfoData.split = 0;
    if (gRaceInfoData.mode == 2 && GetHumanPlayerCount() > 1) {
        gRaceInfoData.split = 1;
    }
    gRaceInfoData.active = 1;
    if (gRaceInfoData.mode == 0) {
        gRaceInfoData.active = 0;
    }
}

void ResetFrameTimes(void) {
    int i;
    for (i = 0; i < sizeof(gFrameTimes.values) / sizeof(gFrameTimes.values[0]); i++) {
        gFrameTimes.values[i] = 0.0f;
    }
    gFrameTimes.unk200 = 0;
    gFrameTimes.unk204 = GetMilliseconds();
    gFrameTimes.unk208 = 0;
}

int HasArenaOverlay(void) { return gOverlaySet.arena != 0; }

int IsPlayerFinished(int player) {
    u32 flags = GetWorldRaceOpts()->type;
    int index = GetViewTargetCar(player);
    RacerState* r = GetCarInfoByIndex(index);
    if (!IsCarRacing(index)) {
        return 1;
    }
    if (flags & 0x100) {
        return r->state == 3 || r->done;
    }
    return 0;
}

int AreAllPlayersFinished(void) {
    int i;
    for (i = 0; i < gRaceInfo->numPlayers; i++) {
        if (!IsPlayerFinished(i)) {
            return 0;
        }
    }
    return 1;
}

int IsClosureOverlayDone(void) { return gOverlaySet.closure->IsDone(); }

int fn_80005694(void) { return GetCarInfoByIndex(0)->state == 1; }

void SetPlayerNextOverlay(int player, GameOverlay* overlay) { gOverlaySet.players[player].next = overlay; }

void SetNextOverlay(GameOverlay* overlay) {
    int n = gRaceInfo->numPlayers;
    int i;
    for (i = 0; i < n; i++) {
        SetPlayerNextOverlay(i, overlay);
    }
}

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

void fn_800057BC(void) {
    if (lbl_8055F024) {
        fn_80230DA0();
    }
}

void ChooseOverlays(void) {
    int n;
    int i;
    if (GetPhysicsFlags() & 0x4000) {
        SetNextOverlay(gOverlaySet.interlude);
    } else if (gOverlaySet.preRace && !gOverlaySet.preRace->IsDone()) {
        SetNextOverlay(gOverlaySet.preRace);
    } else if (fn_80005694()) {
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

void DrawOverlays(void) {
    int i;
    int n = GetViewCount();
    GameOverlay* overlay2;
    GameOverlay* overlay;
    int j;
    int x;
    int y;
    int w;
    int h;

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

void fn_80005B6C(void) {}

void fn_80005B70(int unk) {}

void DrawPaTestPrompt(void) {
    char buf[32];
    f32 t;
    f32 now;
    if (OptPaTest()) {
        t = GetEvent(GetPhysicsRaceOpts()->event)->node->GetFloat("pa_sample_request_t");
        now = gRaceInfo->time;
        if (now > t) {
            if (now - t < 2.0f) {
                DrawPlayerNameBox("Please trigger PA", 0);
            }
        } else {
            sprintf(buf, "%.1f seconds til grab", t - now);
            DrawPlayerNameBox(buf, 0);
        }
    }
}

// Not referenced in the final game; kept for their strings.
static void DrawWaitingForOthers(void) { DrawPlayerNameBox("Other players are still racing", 0); }

static void DrawPressPrompt(char* buf, const char* button, const char* action) {
    sprintf(buf, "Press  %s  to  %s", button, action);
}

static void DrawReplayPrompt(char* buf, const char* button) { sprintf(buf, "Press %s to view replay", button); }

void UpdateOverlayFrameTime(void) {
    int now = GetMilliseconds();
    f32 dt = (now - gOverlayLastTime) / 1000.0f;
    gOverlayFrameTime = MAX(0.0f, dt);
    gOverlayLastTime = now;
}

inline const char* ClosureOverlay::GetName(void) { return "ClosureOverlay"; }

inline void ClosureOverlay::DrawContinue(void) {
    f32 x;
    f32 y;
    if (GetGameMode()->HasClosure() && GetGameMode()->CanContinue() && !IsDone()) {
        x = GetDashScreenRight() - 132.0f;
        y = 95.0f + GetScreenBottom();
        DrawContinueBackground(x - 35.0f, y, kOverlayFullScale.value);
        DrawFormattedString(0xFFFFFFFF, 0x11, "Continue", 0.6f, x, y);
    }
}

inline int ClosureOverlay::IsDone(void) { return done; }

inline void ClosureOverlay::ShowMessage(int player) {
    const char* msg = 0;
    if (gRaceInfo->stats->impaired) {
        msg = "Your car is impaired";
    }
    if (msg) {
        ShowMessageText(msg, player);
    }
}

inline const char* ArenaIntroOverlay::GetName(void) { return "ArenaIntroOverlay"; }

inline const char* IntroOverlay::GetName(void) { return "IntroOverlay"; }

inline const char* ResultsOverlay::GetName(void) { return "ResultsOverlay"; }

inline ResultsOverlay::ResultsOverlay(void) {
    art = gArtGet("uielems.art");
    popup = gArtGet("popup1.art");
    layout = LoadOverlayLayout("resmenu_lyt.val");
    Reset();
}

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
        gOverlaySet.postRace = (WaitOverlay*)new ("PostRaceOverlay") ArenaPostRaceOverlay;
    } else {
        gOverlaySet.postRace = 0;
    }
    if (gResultsOverlay) {
        gResultsOverlay->Attach();
        gOverlaySet.results = gResultsOverlay;
    } else {
        gOverlaySet.results = new ("ResultsOverlay") ResultsOverlay;
    }
    gOverlaySet.unk60 = 0;
}

void EndRaceFromResults(bool restart, bool retry) {
    gResultsChoice.restart = restart;
    gResultsChoice.retry = retry;
    PausePhysics();
    FadeOutAndEndRaceIfIdle();
}

void ClosureOverlay::Draw(void) {
    const char* msg;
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

void ClosureOverlay::DrawPlayer(int player) {
    if (Finished() && HasArenaOverlay()) {
        GetGameMode()->DrawPlayerClosure(player);
    }
}

void ArenaIntroOverlay::Draw(void) {
    if (!DrawArenaIntro(gRaceInfo->player) && gRaceInfo->numViews == gRaceInfo->numPlayers) {
        UpdateDashHelper();
    }
}

void IntroOverlay::Draw(void) {
    gRaceInfoData.flags &= ~0x87;
    gRaceInfoData.flags &= ~0x600;
    gOverlaySet.players[gRaceInfo->player].active->Draw();
}

int IntroOverlay::HandleKey(int player, u32 type, int key) {
    return gOverlaySet.players[player].active->HandleKey(player, type, key);
}

void InterludeOverlay::Draw(void) { UpdateInterludeMessage(); }

void ArenaOverlay::Draw(void) {
    int player = gRaceInfo->player;
    SetScreenViewports(gRaceInfo->numPlayers);
    gOverlaySet.players[player].racing->Draw();
    DrawArenaOverlay(player);
}

int ArenaOverlay::HandleKey(int player, u32 type, int key) {
    if ((gRaceInfo->flags & 4) && gOverlaySet.players[player].racing->HandleKey(player, type, key)) {
        return 1;
    }
    if (type == 1000) {
        return HandleMasterKey(player, key);
    }
    return 0;
}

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

void ResultsOverlay::MoveSelection(int dir) {
    selection += dir;
    if (selection < 0) {
        selection = 0;
    }
    if (selection >= 3) {
        selection = 2;
    }
}

int ResultsOverlay::HandleMenuKey(int player, u32 type, int key) {
    int handled = 0;
    int i;
    if (type == 1000) {
        u16 k = key;
        switch (state) {
        case kPageMenu:
            if (k == 'X') {
                EndRaceFromResults(selection == 2, selection == 1);
                PlayDashSounds();
                handled = 1;
            } else if (k == kKeyUp || k == kKeyDown) {
                MoveSelection(k == kKeyUp ? -1 : 1);
                for (i = 0; i < 3; i++) {
                    if (selection == 2) {
                        AreRivalsEnabled();
                    }
                }
                UpdateUIPulse(1);
                PlayNextSound();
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

static inline f32 Clamp01(f32 x) {
    f32 v = MIN(kOverlayFullScale.value, x);
    return MAX(v, 0.0f);
}

static inline f32 SlideIn(f32 t, f32 delay) {
    const f32 fraction = Clamp01((t - delay) / kOverlaySlideDuration.value);
    return kOverlayOffscreen.value + fraction * kOverlaySlideDistance.value;
}

namespace {
const OverlayConstant kOverlayFullScale = {1.0f};
const OverlayConstant kOverlayKioskLabelScale = {1.2f};
const OverlayConstant kOverlayNoTime = {-1.0f};
} // namespace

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
    DrawDashSolidRect(0x7F000000, kOverlayBackdropLeft.value, kOverlayBackdropTop.value,
                 kOverlayBackdropWidth.value, kOverlayBackdropHeight.value);
    if (layout) {
        DrawLayoutArtByName(layout, "back_art", "back_artset", 0);
    }
    sin(kOverlayPulseFrequency.value * (kOverlaySecondsPerMillisecond.value * GetMilliseconds()));
    if (layout) {
        elapsed = kOverlaySecondsPerMillisecond.value * (GetTime() - start);
        if (elapsed < kOverlayStartSoundThreshold.value) {
            UpdateUIPulse(1);
        }
        OverlayMenuRow items[3] = {
            {0, 0.0f, "continue_text", "continue_button"},
            {1, 0.0f, "restart_text", "restart_button"},
            {2, 0.0f, "replay_text", "replay_button"},
        };
        items[0].x = SlideIn(elapsed, 0.0f);
        items[1].x = SlideIn(elapsed, kOverlayRestartDelay.value);
        items[2].x = SlideIn(elapsed, kOverlayReplayDelay.value);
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
            button = *layout->FindBox(item->button);
            button.pos.x += item->x;
            DrawLayoutArtPart(layout, &button, "menu_artset", frame);
            if (selected) {
                button.pos.x -= 0.5f * button.w * pulse;
                button.pos.y -= 0.5f * button.h * pulse;
                button.w *= kOverlayFullScale.value + pulse;
                button.h *= kOverlayFullScale.value + pulse;
                button.color = ARGB(alpha, button.color >> 16, button.color >> 8, button.color);
                DrawLayoutArtPart(layout, &button, "menu_artset", 1);
            }
            DrawTextElemDefault(&text);
        }
        DrawContinueOverlay();
    }
}

namespace {
// Keep these constants after DrawMenu so the pulse half is emitted first.
const OverlayConstant kOverlayBackdropLeft = {-428.0f};
const OverlayConstant kOverlayBackdropTop = {241.0f};
const OverlayConstant kOverlayBackdropWidth = {855.0f};
const OverlayConstant kOverlayBackdropHeight = {482.0f};
const OverlayConstant kOverlayPulseFrequency = {4.0f};
const OverlayConstant kOverlaySecondsPerMillisecond = {0.001f};
const OverlayConstant kOverlaySlideDuration = {0.25f};
} // namespace

namespace {
const OverlayConstant kOverlayStartSoundThreshold = {0.2f};
const OverlayConstant kOverlayOffscreen = {700.0f};
const OverlayConstant kOverlaySlideDistance = {-700.0f};
const OverlayConstant kOverlayRestartDelay = {0.05f};
const OverlayConstant kOverlayReplayDelay = {0.1f};
} // namespace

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

    for (i = 0; i < GetHumanPlayerCount(); i++) {
        r = GetCarInfoByOrder(i);
        y = y0 - 54.0f * i;
        DrawSpriteWithSize(art, 0, x0, y - 21.6f, 200.0f, 27.0f);
        x = x0;
        x += 54.0f;
        if (r->params.flags & 1) {
            DrawFormattedString(0xFFFFFF00, 0x41, "%d", 1.5f, x, y - 21.6f - 27.0f, r->params.x8);
            x += 85.0f;
        } else if (r->params.flags & 2) {
            t = r->params.xC;
            if (t < 0.0f) {
                SafeSprintf(buf, sizeof(buf), "--:--");
            } else {
                int sec = t;
                SafeSprintf(buf, sizeof(buf), "%d:%02d", sec, (int)(100.0f * t) - sec * 100);
            }
            DrawFormattedString(0xFFFFFF00, 0x41, "%s", 1.5f, x, y - 21.6f - 27.0f, buf);
            x += 135.0f;
        } else {
            DrawFormattedString(0xFFFFFF00, 0x41, "%s", 1.5f, x, y - 21.6f - 27.0f, FormatIntegerWithSuffix(i + 1, place));
            x += 85.0f;
        }
        DrawFormattedString(0xFFFFFF00, 0x21, "%s", kOverlayFullScale.value, x, y - 21.6f - 27.0f, r->setup.name);
    }
}

void KioskDeadDriverOverlay::Draw(void) {
    char buf[0x48];
    if (gRaceInfo->truck->raceFlags & 0x10) {
        sprintf(buf, "Press %s to RESET", gResetButtonName);
        DrawColoredTextWithShadow(0xFFFFFFFF, 0x14, "%s", kOverlayKioskLabelScale.value, 0.0f, 125.0f, buf);
    }
}

void ResetRaceOverlays(void);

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
    if (gOverlaySet.unk60) {
        delete gOverlaySet.unk60;
    }
    memset(&gOverlaySet, 0, sizeof(gOverlaySet));
    FreeVolumeHandle(&gDashboardVolumeHandle);
    FreeDashHelper();
    DeleteDashSoundPlayer();
    FreeDashText();
    EnableKeyboardBindings();
    LoadingStop2();
}

void ResetRaceOverlays(void) {
    int i;
    SetVolumeClamped(gDashboardVolumeHandle, kOverlayFullScale.value);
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

void ResetOverlaysForReplay(void) {
    ResetRaceOverlays();
    gOverlayLastTime = GetMilliseconds();
}

void DrawRaceOverlay(void) {
    PlainValMatrix cam;
    gRaceInfoData.info = GetRaceProgress();
    gRaceInfoData.time = GetWorldTime();
    gRaceInfoData.numViews = GetViewCount();
    ResetTransformMatrix(&cam);
    SetRenderCamera(&cam);
    f32 wide = 1.4396f;
    f32 narrow = 0.82625633f;
    SetupCameraProjection(kOverlayFullScale.value, 1000.0f, gRaceInfoData.numViews > 2 ? narrow : wide);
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
    fn_800057BC();
    LoadingFadeOut();
}

void DrawReplayOverlay(int) {
    PlainValMatrix cam;
    UpdateOverlayFrameTime();
    ResetTransformMatrix(&cam);
    SetRenderCamera(&cam);
    SetupCameraProjection(kOverlayFullScale.value, 1000.0f, DegToRad(82.5f));
    gRaceInfoData.player = 0;
    gRaceInfoData.view = GetViewCar(0);
    gRaceInfoData.racer = GetCarInfo(gRaceInfo->view);
    gRaceInfoData.truck = gRaceInfo->racer->draw;
    gRaceInfoData.stats = &gRaceInfo->racer->params;
    gRaceInfoData.time = GetWorldTime();
    gOverlaySet.replay->Draw();
    fn_800057BC();
    FlushDashDrawing();
    ResetTevAlpha();
}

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

void fn_80007498(void) { ClearDashDrawing(); }

int IsReplayChosen(void) { return gResultsChoice.active && gResultsChoice.restart; }

int IsRetryChosen(void) { return gResultsChoice.active && gResultsChoice.retry; }

int SendOverlayKey(int player, u32 type, int key);

int HandleRaceOverlayKey(int key) {
    if (LoadingHandleKey(key)) {
        return 1;
    }
    if (HandlePopupInput(key)) {
        return 1;
    }
    return SendOverlayKey(FindDriverIndex(GetLastKeyChannel()), 1000, key);
}

int SendOverlayKey(int player, u32 type, int key) {
    GameOverlay* overlay = gOverlaySet.players[player].next;
    if (overlay) {
        return overlay->HandleKey(player, type, key);
    }
    return 0;
}

int fn_800075A0(int player) {
    GameOverlay* overlay = gOverlaySet.players[player].next;
    return overlay != gOverlaySet.closure && overlay != gOverlaySet.postRace && overlay != gOverlaySet.results;
}

inline void ClosureOverlay::Enter(void) {
    times[gRaceInfo->player] = gRaceInfo->time;
    if (AreAllPlayersFinished()) {
        endTime = gRaceInfo->time;
    }
    StartReturnToCarCam(gRaceInfo->player);
}

inline void ClosureOverlay::ChooseCamera(void) {
    if (!(gRaceInfo->truck->raceFlags & 0x20)) {
        SetRacingCamera(0x20, gRaceInfo->player);
    }
}

inline int ClosureOverlay::HandleKey(int player, u32 type, int key) {
    if (player != 0) {
        return 0;
    }
    if (type == 1000) {
        return HandleMasterKey(player, key);
    }
    return 0;
}

inline ArenaIntroOverlay::~ArenaIntroOverlay(void) {}

inline int ArenaIntroOverlay::IsFullScreen(void) { return 1; }

inline ResultsOverlay::~ResultsOverlay(void) {
    if (layout) {
        delete layout;
    }
    gArtForget(popup);
    gArtForget(art);
}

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

inline int ResultsOverlay::IsFullScreen(void) { return 1; }

inline void ResultsOverlay::ChooseCamera(void) { SetRacingCamera(0x20, -1); }

inline int ResultsOverlay::HandleKey(int player, u32 type, int key) {
    if (player != 0) {
        return 0;
    }
    return HandleMenuKey(player, type, key);
}

inline void ReplayOverlay::Draw(void) {
    if (gRaceInfo->event->type & 0x200) {
        DrawArenaReplayOverlay(gRaceInfo->player);
    }
}

inline const char* ArenaOverlay::GetName(void) { return "ArenaOverlay"; }

inline void KioskDeadDriverOverlay::ChooseCamera(void) {}

inline const char* KioskDeadDriverOverlay::GetName(void) { return "KioskDeadDriverOverlay"; }

inline const char* InterludeOverlay::GetName(void) { return "InterludeOverlay"; }

inline void ArenaPreRaceOverlay::Reset(void) {
    unk4 = !IsLongIntroMode();
    unk5 = 0;
}

inline void ArenaPreRaceOverlay::ChooseCamera(void) { SetRacingCamera(0xB, -1); }

inline int ArenaPreRaceOverlay::IsDone(void) { return unk4; }

inline void ArenaPreRaceOverlay::Draw(void) {
    if (!DrawArenaPreRace()) {
        unk5 = 1;
    }
}

inline int ArenaPreRaceOverlay::HandleKey(int player, u32 type, int key) {
    if (type == 1000) {
        return HandleMasterKey(player, key);
    }
    return 0;
}

inline const char* ArenaPreRaceOverlay::GetName(void) { return "ArenaPreRaceOverlay"; }

inline void ArenaPostRaceOverlay::Reset(void) { unk4 = 0; }

inline int ArenaPostRaceOverlay::IsDone(void) { return unk4; }

inline void ArenaPostRaceOverlay::ChooseCamera(void) { SetRacingCamera(0xB, -1); }

inline void ArenaPostRaceOverlay::Draw(void) {
    if (!DrawArenaPostRace()) {
        unk4 = 1;
    }
}

inline int ArenaPostRaceOverlay::HandleKey(int player, u32 type, int key) {
    if (type == 1000) {
        return HandleMasterKey(player, key);
    }
    return 0;
}

inline const char* ArenaPostRaceOverlay::GetName(void) { return "ArenaPostRaceOverlay"; }
