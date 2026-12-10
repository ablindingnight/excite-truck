// Main game loop (0x8000AC98-0x8000C7CC): the table of game modes (draw / key / update / enter /
// leave hooks), mode switching, key routing, per-viewport racing cameras, the idle timeout and the
// race run loop with its post-race bookkeeping. "gameloop" strings name the unit; function names
// are guesses.
// RunRace has the retry, replay and restart loops; game_loop is one frame of update and DrawRaceFrame
// draws it. The 25-entry screen-mode table (gGameModeTable, SetGameMode) is unrelated to the GameMode
// race-rules class.
// Talks to: world, physics, overlay, escape, awards, cammgr, voldash, tedash and the other debug dashes.
#include <string.h>
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/racesetup.h"
#include "game/carinfo.h"
#include "game/joy.h"

const f32 DemoNear = 1;
const f32 DemoFar = 1000;
static const f32 DemoFov[] = {82.5f * 0.017453292f};

// One entry of the game-mode function table gGameModeTable (draw, key, update, enter, leave). Was "GameMode", the name of
// the real GameMode class (gamemode.h) - port ODR. /* Helper name unproven */
struct GameModeEntry {
    void (*draw)(void);         // offset 0x0
    int (*handleKey)(int key);  // offset 0x4
    void (*update)(void);       // offset 0x8
    void (*enter)(void);        // offset 0xC
    void (*leave)(void);        // offset 0x10
};

// Unit-local (port ODR: other units define a different ViewCam).
namespace {
struct ViewCam {
    s32 cam;       // offset 0x0
    s32 next;  // offset 0x4
};
}  // namespace

#include "game/raceresultentry.h"

#include "game/gamelistener.h"
#include "game/cartypes.h"
#include "game/keycode.h"

extern "C" {
extern f32 gDMADrawTime;  // last DMA draw time
void DebugPrint(const char* fmt, ...);  // debug print
int DrawTuneDash(void);
int HandleTuneInput(u32);
int GetLastKeyChannel(void);
void fn_80129374(int i, int x);
int fn_80204024(void);
void BeginWorld(RaceSetup* rs);
void SetWorldCallback(void (*fn)(void), const char* name);
void ClearWorldCallback(void (*fn)(void));
void WaitForResourceSet(const char* name);
void LoadUiFont(void);
void StartAwardRecordAnimation(void);
void LoadTutorialAssets(void);
void LoadCarTexture(void);
void InitVolumeDash(void);
void InitTrackMusicDash(void);
void LoadTedashValues(void);
void ResumePhysics(void);
void PausePhysics(void);
void SyncOptionInt(int slot, const char* name, s32* value);
void SetOptionInt(int slot, const char* name, s32 value);
void fn_80265D74(void);
void MemForbidWhenDisabled(void);
void MemAllowWhenDisabled(void);
void ClearSoundPrimaryOnly(void);
void SetPrimaryOnlyFlag(void);
void ResetProf(void);
void fn_80127954(void);
void SetScanlineEffect(int unk);
void fn_80265D78(void);
void FreeTedash(void);
void FreeTrackMusicDash(void);
void FreeVolumeDash(void);
void ForgetSplitScreenCarTexture(void);
void UnloadTutorialAssets(void);
void ClearAwardDisplay(void);
void FreeUIText(void);
void EndWorld(RaceSetup* rs);
void StartPostRacePhysics(int unk);
void FinalizeRaceResults(void);
void FillRaceStandings(RaceStandings* res);
CarInfo* GetCarInfo(int index);
int fn_80231504(int unk);
void DrawPopup(void);
void BeginRenderFrame(void);
int IsPopupActive(void);
void DrawWorld(int a, void (*draw)(void));
void DrawWhiteout(void);
void DrawLetterboxBars(int unk);
int GetWorldFadeAlpha(void);
void FillScreen(u32 color);
void FinishRenderFrame(void);
int GetViewCount(void);
void fn_802D08C4(int unk);
void FinishVideoFrame(void);
void SetVolumeDashCallbacks(int (*fn)(int, int), void (*draw)(void));
int HandleTutorialMenuChoice(int);
int fn_80265D64(void);
void RestartPhysics(void);
int fn_80265D6C(void);
void fn_80265D54(int unk);
void fn_80265D50(void);
void DisableHumanAwards(void);
void SetTrackMusicCallbacks(int (*fn)(int), int unk);
int FindDriverIndex(int pad);
int HandlePopupInput(int key);
int IsPhysicsPaused(void);
int GetViewTargetCar(int player);
void SetViewTargetCar(int index, int player);
int fn_801E868C(int player, s32* type, s32* arg);
int fn_801E7DF0(int player);
void fn_801E7E04(int player, int unk);
int IsHomeButtonActive(void);
int TutorialAllowsPause(void);
void SetInputChannel(int unk);
void ProcessPlayerInput(void);
int GetPhysicsFlags(void);
int IsKeyWaiting(void);
u32 ReadKey(void);
#ifdef __MWERKS__
int IsVolumeDashOpen(void);  // defined char in voldash.cpp; MWCC callees extend r3, retail callers read it whole
#else
char IsVolumeDashOpen(void);  /* PORT: the definition's width (x86 leaves the upper bits undefined) */
#endif
void StartPhysicsMode(int a, int b);
int GetMilliseconds(void);
int ReadJoyStatus(JoyStatus* pad, int index);
int GetWorldNumPlayers(void);
void SetCameraNextMode(int cam, int player, int unk);
void UpdateWorld(void);
void UpdatePhysicsDeltaTime(void);
int GetRaceState(void);
#ifdef __MWERKS__
int IsRaceAbortRequested(void);  // defined char in unk_80127398.cpp; MWCC callees extend r3, retail callers read it whole
#else
char IsRaceAbortRequested(void);  /* PORT: the definition's width (x86 leaves the upper bits undefined) */
#endif
void FadeOutAndEndRaceIfIdle(void);
void SubmitAwards(void);
void ResetTransformMatrix(PlainValMatrix* cam);
void SetRenderCamera(PlainValMatrix* cam);
void SetupCameraProjection(f32 a, f32 b, f32 c);
void DrawColoredTextWithShadow(u32 color, int flags, const char* fmt, f32 scale, f32 x, f32 y, ...);
void FlushDashDrawing(void);
void ResetTevAlpha(void);

// overlay.cpp / escape.cpp / replay.cpp / raceload.cpp (C++ linkage; this part of the file sits in an extern "C" block)
extern "C++" {
void CheckRaceWeather(RaceSetup* rs);
void ResetRaceOverlays(void);
int fn_800075A0(int player);
int SendOverlayKey(int player, u32 type, int key);
void InitRaceOverlays(void);
void ShutdownRaceOverlays(void);
void InitEscapeMenu(void);
void FreeEscapeMenu(void);
void OpenEscapeMenu(int (*callback)(int), void (*draw)(void), int item);
void ShowMissingControllerMenu(int (*callback)(int), void (*draw)(void), int item);
int IsEscapeMenuActive(void);
int CheckForMissingController(void);
int IsRetryChosen(void);
int IsReplayChosen(void);
void fn_80009C80(void);
int TakeRestartRequest(void);
int TakeReplayRequest(void);
}

void AiStubModeDraw(void);
int AiStubModeKey(int key);
void Stub6ModeDraw(void);
int Stub6ModeKey(int key);
void DrawLodDebugInfo(void);
int HandleDebugInput(int key);
void DeityModeDraw(void);
int DeityModeKey(int key);
void ProfModeDraw(void);
int ProfModeKey(int key);
void fn_8018BF5C(void);
int fn_8018BF54(int key);
void DrawSoundDashMenu(void);
int HandleSoundControlInput(int key);
void fn_80296070(void);
int fn_80296068(int key);
void TerrEditModeDraw(void);
int TerrEditModeKey(int key);
void TerrEditModeUpdate(void);
void TerrEditModeEnter(void);
void TerrEditModeLeave(void);
void DrawInterludeEditor(void);
int HandleInterludeKey(int key);
void DrawArenaPage(void);
int HandleArenaPageKey(int key);
void UpdateArenaPage(void);
void EnterArenaPage(void);
void LeaveArenaPage(void);
void DrawArtAnimViewer(void);
int HandleArtTimingKey(int key);
void Stub16ModeDraw(void);
void DrawVolumeDash(void);
int HandleVolumeDashKey(int key);
void UpdateVolumeDash(void);
void OpenVolumeDash(void);
void CloseVolumeDash(void);
void fn_80204A50(void);
void DrawGarageTweaks(void);
int HandleGarageInput(int key);
void ResetTweakFadeTimer(void);
void LeaveGarageTweaks(void);
void DrawTedash(void);
int HandleTedashKey(int key);
void UpdateTedash(void);
void EnterTedash(void);
void LeaveTedash(void);
void OvEditModeDraw(void);
int OvEditModeKey(int key);
void OvEditModeUpdate(void);
void OvEditModeEnter(void);
void OvEditModeLeave(void);
void DrawTrackMusicMenu(void);
int HandleTrackMusicKey(int key);
void UpdateTrackMusicMenu(void);
void OpenTrackMusicMenu(void);
void CloseTrackMusicMenu(void);
}

void DrawRaceOverlay(void);
int HandleRaceOverlayKey(int key);
void fn_80007498(void);
void EnterEscapeMenu(void);
void LeaveEscapeMenu(void);
void UpdateMissingController(void);
void DrawEscapeMenu(void);
int HandleEscapeMenuKey(int key);
int IsLoadingDone(void);
int IsLoadingActive(void);
void LoadingUpdate(void);
void AchievementsClearRace(void);
void AchievementsCommitRace(void);
int OptE3Demo(void);
void OptDirectToTrack(void);
int OptProfile(void);

void fn_8000AC98(void);
int fn_8000AC9C(int key);
void fn_8000ACA4(void);
void fn_8000ACA8(void);
void fn_8000ACAC(void);
void DrawTuneMode(void);
int HandleTuneModeKey(int key);
void fn_8000AD20(void);
int fn_8000AD24(int key);
void DrawDemoText(void);

// Index into gGameModeTable (SetGameMode, gGameModeIndex): which overlay draws and takes keys.
// Rows 5, 6, 11 and 23 have no name yet. kModeEscapeMenu, kModeVolumeDash and kModeTrackMusic are
// modal: SetGameMode does not record them in gGameModeIndex.
enum GameModeIndex {
    kModeRace = 0,
    kModeEscapeMenu = 1,
    kModeAiStub = 2,
    kModeStub6 = 3,
    kModeLodDebug = 4,
    kModeDeity = 7,
    kModeProf = 8,
    kModeCar = 9,
    kModeSoundDash = 10,
    kModeDemoText = 12,
    kModeTerrEdit = 13,
    kModeInterludeEditor = 14,
    kModeArenaPage = 15,
    kModeArtAnimViewer = 16,
    kModeStub16 = 17,
    kModeVolumeDash = 18,
    kModeTune = 19,
    kModeGarageTweaks = 20,
    kModeTedash = 21,
    kModeOvEdit = 22,
    kModeTrackMusic = 24
};

GameModeEntry gGameModeTable[25] = {
    {DrawRaceOverlay, HandleRaceOverlayKey, NULL, NULL, NULL},
    {DrawEscapeMenu, HandleEscapeMenuKey, UpdateMissingController, EnterEscapeMenu, LeaveEscapeMenu},
    {AiStubModeDraw, AiStubModeKey, NULL, NULL, NULL},
    {Stub6ModeDraw, Stub6ModeKey, NULL, NULL, NULL},
    {DrawLodDebugInfo, HandleDebugInput, NULL, NULL, NULL},
    {fn_80007498, NULL, NULL, NULL, NULL},
    {fn_8000AD20, fn_8000AD24, NULL, NULL, NULL},
    {DeityModeDraw, DeityModeKey, NULL, NULL, NULL},
    {ProfModeDraw, ProfModeKey, NULL, NULL, NULL},
    {fn_8018BF5C, fn_8018BF54, NULL, NULL, NULL},
    {DrawSoundDashMenu, HandleSoundControlInput, NULL, NULL, NULL},
    {fn_80296070, fn_80296068, NULL, NULL, NULL},
    {DrawDemoText, NULL, NULL, NULL, NULL},
    {TerrEditModeDraw, TerrEditModeKey, TerrEditModeUpdate, TerrEditModeEnter, TerrEditModeLeave},
    {DrawInterludeEditor, HandleInterludeKey, NULL, NULL, NULL},
    {DrawArenaPage, HandleArenaPageKey, UpdateArenaPage, EnterArenaPage, LeaveArenaPage},
    {DrawArtAnimViewer, HandleArtTimingKey, NULL, NULL, NULL},
    {Stub16ModeDraw, NULL, NULL, NULL, NULL},
    {DrawVolumeDash, HandleVolumeDashKey, UpdateVolumeDash, OpenVolumeDash, CloseVolumeDash},
    {DrawTuneMode, HandleTuneModeKey, NULL, fn_80204A50, NULL},
    {DrawGarageTweaks, HandleGarageInput, NULL, ResetTweakFadeTimer, LeaveGarageTweaks},
    {DrawTedash, HandleTedashKey, UpdateTedash, EnterTedash, LeaveTedash},
    {OvEditModeDraw, OvEditModeKey, OvEditModeUpdate, OvEditModeEnter, OvEditModeLeave},
    {fn_8000AC98, fn_8000AC9C, fn_8000ACA4, fn_8000ACA8, fn_8000ACAC},
    {DrawTrackMusicMenu, HandleTrackMusicKey, UpdateTrackMusicMenu, OpenTrackMusicMenu, CloseTrackMusicMenu},
};

// Not referenced in the final game; kept for their strings.
static void DrawPressTwo(void) {
    DebugPrint("gameloop: press 2 to start!");
    WaitForResourceSet("press2.tex");
}

// Six-word static built by an inline constructor (first word stored first).

ViewCam gRacingCams[4];
s32 racing_camera_tab[8];  // allowed racing cameras
ValVec3 lbl_8034F5F8;
ValVec3 lbl_8034F604;

GameModeEntry* gCurrentGameMode;  // current mode
u8 gRaceRunning;         // race running
u8 gRaceAborted;
s32 gLastInputTime;        // last input time
s32 gGameModeIndex;        // last mode
s32 gRacingCameraCount;        // camera count
s32 gModeOwnerPad;        // mode owner pad
s32 gConsecutiveRaces;        // consecutive races
u8 gVolumeDashFromEscape;
u8 gHomeButtonWasActive;

void fn_8000AC98(void) {}

int fn_8000AC9C(int key) { return 0; }

void fn_8000ACA4(void) {}

void fn_8000ACA8(void) {}

void fn_8000ACAC(void) {}

void DrawTuneMode(void) {
    if (!DrawTuneDash()) {
        DrawRaceOverlay();
    }
}

int HandleTuneModeKey(int key) {
    if (HandleTuneInput(key)) {
        return 1;
    }
    return HandleRaceOverlayKey(key);
}

void fn_8000AD20(void) {}

int fn_8000AD24(int key) { return 0; }

int ShouldSaveTextStateForDraw(void) {
    switch (gCurrentGameMode - gGameModeTable) {
    case kModeRace:
    case kModeEscapeMenu:
    case kModeVolumeDash:
        return 0;
    }
    return 1;
}

int fn_8000AD84(void) {
    switch (gCurrentGameMode - gGameModeTable) {
    case kModeEscapeMenu:
    case kModeVolumeDash:
    case kModeTrackMusic:
        return 1;
    }
    return 0;
}

void SetGameMode(int mode) {
    if (mode != kModeEscapeMenu && mode != kModeVolumeDash && mode != kModeTrackMusic) {
        gGameModeIndex = mode;
    }
    if (gCurrentGameMode && gCurrentGameMode->leave) {
        gCurrentGameMode->leave();
    }
    if ((gCurrentGameMode = &gGameModeTable[mode]) && gCurrentGameMode->enter) {
        gCurrentGameMode->enter();
    }
    gModeOwnerPad = GetLastKeyChannel();
}

void SetBankVolumesForPause(int x) {
    for (int i = 0; i < 2; i++) {
        fn_80129374(i, x);
    }
}

void OnWorldResetOverlays(void) { ResetRaceOverlays(); }

int IsRacingCamera(s32 cam) {
    for (int i = 0; i < gRacingCameraCount; i++) {
        if (cam == racing_camera_tab[i]) {
            return 1;
        }
    }
    return 0;
}

void InitRacingCameras(u32 flags) {
    racing_camera_tab[0] = 4;
    gRacingCameraCount = 1;
}

void gameloop_begin(RaceSetup* rs) {
    ViewCam* c;
    int i;

    gLastInputTime = 0;
    gConsecutiveRaces = 0;
    int terrEdit = fn_80204024();  // terrpick: start in the terrain editor (always 0)
    gGameModeIndex = kModeRace;
    BeginWorld(rs);
    SetWorldCallback(OnWorldResetOverlays, "gameloop");
    WaitForResourceSet("overlays.res");
    ((void (*)(void))CheckRaceWeather)();  // retail passes no argument (r3 is left over)
    LoadUiFont();
    StartAwardRecordAnimation();
    LoadTutorialAssets();
    LoadCarTexture();
    InitRaceOverlays();
    InitEscapeMenu();
    InitVolumeDash();
    InitTrackMusicDash();
    LoadTedashValues();
    ResumePhysics();
    InitRacingCameras(rs->opts.type);
    for (i = 0; i < 4; i++) {
        c = &gRacingCams[i];
        memset(c, 0, sizeof(*c));
        s32 cam = racing_camera_tab[0];
        SyncOptionInt(i + 12, "last_race_cam", &cam);
        if (cam >= 0x22 || cam < 0) {
            DebugPrint("gameloop_begin: Viewport %d has out-of-range racing cam %d, resetting to racing_camera_tab[0]",
                        i, cam);
            cam = racing_camera_tab[0];
        } else if (!IsRacingCamera(cam)) {
            cam = racing_camera_tab[0];
        }
        c->cam = cam;
        c->next = 0x22;
    }
    gRaceAborted = 0;
    gRaceRunning = 1;
    gCurrentGameMode = NULL;
    SetGameMode(terrEdit ? kModeTerrEdit : kModeRace);
    fn_80265D74();
    MemForbidWhenDisabled();
    ClearSoundPrimaryOnly();
    ResetProf();
    SetScanlineEffect(0);
}

void gameloop_end(RaceSetup* rs) {
    int i;
    fn_80127954();
    MemAllowWhenDisabled();
    fn_80265D78();
    for (i = 0; i < 4; i++) {
        SetOptionInt(i + 12, "last_race_cam", gRacingCams[i].cam);
    }
    FreeTedash();
    FreeTrackMusicDash();
    FreeVolumeDash();
    FreeEscapeMenu();
    ShutdownRaceOverlays();
    ForgetSplitScreenCarTexture();
    UnloadTutorialAssets();
    ClearAwardDisplay();
    FreeUIText();
    ClearWorldCallback(OnWorldResetOverlays);
    EndWorld(rs);
}

void gameloop_postrace(RaceStandings* res) {
    RaceResultEntry* e;
    int i;
    StartPostRacePhysics(1);
    FinalizeRaceResults();
    if (res) {
        FillRaceStandings(res);
        res->aborted = gRaceAborted;
        if (!gRaceAborted) {
            gConsecutiveRaces++;
        }
        res->races = gConsecutiveRaces;
        DebugPrint("gameloop_postrace: Player ran %i consecutive races.", gConsecutiveRaces);
        for (i = 0, e = (RaceResultEntry*)res; i < res->count; i++, e++) {
            e->value = GetCarInfo(i)->setup.driver;
        }
    }
}

/* Helper name unproven: unused, so MWCC drops the function but keeps its string in .data */
static const char* InterludeKey(void) { return "interlude_disabled"; }

void DrawActiveGameMode(void) {
    if (gCurrentGameMode->draw) {
        if (ShouldSaveTextStateForDraw()) {
            int saved = fn_80231504(0);
            gCurrentGameMode->draw();
            fn_80231504(saved);
        } else {
            gCurrentGameMode->draw();
        }
    }
}

void DrawGameModeAndPopup(void) {
    DrawActiveGameMode();
    DrawPopup();
}

void DrawRaceFrame(void) {
    BeginRenderFrame();
    DrawWorld(1, IsPopupActive() ? DrawGameModeAndPopup : DrawActiveGameMode);
    DrawWhiteout();
    DrawLetterboxBars(0);
    if (GetWorldFadeAlpha() && IsLoadingDone()) {
        FillScreen(GetWorldFadeAlpha() << 24);
    }
    FinishRenderFrame();
    GetViewCount();
    fn_802D08C4(0);
    FinishVideoFrame();
    fn_802D08C4(1);
}

int ValueNode::GetBool(const char* key, int def) {
    if (Has(key)) {
        return GetBoolValue(key);
    }
    return def;
}

void DrawGameMode(void) {
    if (gGameModeTable[gGameModeIndex].draw) {
        gGameModeTable[gGameModeIndex].draw();
    }
}

int HandleVolumeDashChoice(int choice, int key);

void EnterVolumeDash(u8 replay) {
    gVolumeDashFromEscape = replay;
    SetGameMode(kModeVolumeDash);
    SetVolumeDashCallbacks(HandleVolumeDashChoice, gVolumeDashFromEscape ? DrawGameMode : NULL);
}

int HandleEscapeMenuChoice(int choice) {
    int resume = 1;
    if (!HandleTutorialMenuChoice(choice)) {
        switch (choice) {
        case 0:
            break;
        case 1:
            if (!fn_80265D64()) {
                RestartPhysics();
            } else if (fn_80265D6C()) {
                fn_80265D54(2);
            } else {
                DebugPrint("gameloop: ignoring mp client 'restart' request");
            }
            DisableHumanAwards();
            AchievementsClearRace();
            break;
        case 3:
            if (!fn_80265D64()) {
                gRaceRunning = 0;
                gRaceAborted = 1;
            } else if (fn_80265D6C()) {
                gRaceRunning = 0;
            } else {
                fn_80265D50();
            }
            break;
        case 2:
            resume = 0;
            EnterVolumeDash(1);
            break;
        }
    }
    if (resume) {
        SetGameMode(gGameModeIndex);
    }
    return 1;
}

int HandleTrackMusicChoice(int choice) {
    SetGameMode(kModeVolumeDash);
    SetVolumeDashCallbacks(HandleVolumeDashChoice, gVolumeDashFromEscape ? DrawGameMode : NULL);
    if (choice == 1) {
        return 1;
    }
    return 0;
}

int HandleVolumeDashChoice(int choice, int key) {
    if (choice == 2 && (key == 'X' || key == '\r')) {
        SetGameMode(kModeTrackMusic);
        SetTrackMusicCallbacks(HandleTrackMusicChoice, 0);
        return 1;
    }
    if (gVolumeDashFromEscape) {
        SetGameMode(kModeEscapeMenu);
        OpenEscapeMenu(HandleEscapeMenuChoice, DrawGameMode, 2);
    } else {
        SetGameMode(gGameModeIndex);
    }
    return choice == 5;
}

int HandleCameraKey(int player, int key, s32* cam);
int HandlePlayer1CameraKey(int key, s32* cam);

void HandleGameKey(int key, int pad) {
    int player = FindDriverIndex(pad);
    if (player < 0) {
        return;
    }
    if (HandlePopupInput(key)) {
        return;
    }
    if (fn_8000AD84() && pad != gModeOwnerPad) {
        return;
    }
    if (gCurrentGameMode->handleKey && gCurrentGameMode->handleKey(key)) {
        return;
    }
    switch (key) {
    case 0x60:
    case '\n':
    case '~':
    case kKeyPageUp:
    case kKeyPageDown:
        break;
    case kKeyEscape:
        if (!IsEscapeMenuActive() && !GetWorldFadeAlpha() && fn_800075A0(player)) {
            OpenEscapeMenu(HandleEscapeMenuChoice, DrawGameMode, 0);
            SetGameMode(kModeEscapeMenu);
        }
        break;
    case 'P':
    case 'p':
        if (!fn_80265D64() && !IsEscapeMenuActive()) {
            if (IsPhysicsPaused()) {
                ResumePhysics();
                ClearSoundPrimaryOnly();
            } else {
                PausePhysics();
                SetPrimaryOnlyFlag();
            }
        }
        break;
    case kKeyHome:
        if (GetViewTargetCar(player) != -1) {
            SetViewTargetCar(GetViewTargetCar(player), player);
        }
        break;
    case '\\':
        if (!IsPhysicsPaused()) {
            DebugPrint("physics must be paused to start dma test.");
        }
        break;
    default:
        HandlePlayer1CameraKey(key, &gRacingCams[0].cam);
        break;
    }
}

void fn_8000B838(void) {
    ViewCam* c;
    int i;
    s32 type;
    for (i = 0; i < GetViewCount(); i++) {
        c = &gRacingCams[i];
        type = 0;
        s32 arg = 0;
        if (fn_801E868C(i, &type, &arg)) {
            switch (type) {
            case 3:
                if (GetCarInfo(GetViewTargetCar(i))->params.state != 3) {
                    if (fn_801E7DF0(i)) {
                        fn_801E7E04(i, 0);
                    } else {
                        fn_801E7E04(i, 3);
                    }
                }
                break;
            case 0:
                if (GetCarInfo(GetViewTargetCar(i))->params.state != 3) {
                    HandleCameraKey(i, 0, &c->cam);
                }
                break;
            default:
                SendOverlayKey(i, type, arg);
                break;
            }
        }
    }
}

void UpdateGameInput(void) {
    u32 q = IsHomeButtonActive();
    if (q != gHomeButtonWasActive) {
        gHomeButtonWasActive = q;
        if (!IsEscapeMenuActive() && !IsPopupActive() && gCurrentGameMode == gGameModeTable) {
            if (!q) {
                ResumePhysics();
                ClearSoundPrimaryOnly();
            } else {
                PausePhysics();
                SetPrimaryOnlyFlag();
            }
        }
    }
    if (!IsHomeButtonActive() && !IsPopupActive() && !IsLoadingActive() && TutorialAllowsPause() && !GetWorldFadeAlpha() &&
        gCurrentGameMode == gGameModeTable) {
        int m = CheckForMissingController();
        if (m != -1) {
            ShowMissingControllerMenu(HandleEscapeMenuChoice, DrawGameMode, 0);
            SetGameMode(kModeEscapeMenu);
            gModeOwnerPad = m;
        }
    }
    SetInputChannel(-1);
    ProcessPlayerInput();
    if (!(GetPhysicsFlags() & 0x4000)) {
        fn_8000B838();
    }
    if (IsKeyWaiting()) {
        u32 key = ReadKey();
        key = IsHomeButtonActive() ? 0 : key;
        if ((u16)key) {
            if ((GetPhysicsFlags() & 0x4000) && ((u16)key == 'X' || (u16)key == '\r') && !IsEscapeMenuActive() &&
                !IsVolumeDashOpen() && !GetWorldFadeAlpha()) {
                StartPhysicsMode(2, 0);
            } else {
                HandleGameKey((u16)key, GetLastKeyChannel());
            }
        }
    }
}

int IsPlayerSnoozing(void) {
    JoyStatus pad;
    if (OptE3Demo()) {
        int now = GetMilliseconds();
        int active = 0;
        for (int i = 0; i < 4; i++) {
            if (ReadJoyStatus(&pad, i)) {
                for (int j = 0; j < 8; j++) {
                    if (pad.buttons[j]) {
                        active = 1;
                    }
                }
            }
        }
        if (!active && gLastInputTime) {
            if (gLastInputTime && now > gLastInputTime && now - gLastInputTime > 60000) {
                return 1;
            }
        } else {
            gLastInputTime = now;
        }
        return 0;
    }
    return 0;
}


void game_loop(void) {
    ViewCam* c;
    int i;
    for (i = 0; i < GetWorldNumPlayers(); i++) {
        c = &gRacingCams[i];
        if (c->next == 0x22) {
            SetCameraNextMode(c->cam, i, 0);
        } else {
            SetCameraNextMode(c->next, i, 0);
            c->next = 0x22;
        }
    }
    LoadingUpdate();
    UpdateWorld();
    UpdatePhysicsDeltaTime();
    SetBankVolumesForPause(!IsEscapeMenuActive());
    if (gCurrentGameMode->update) {
        gCurrentGameMode->update();
    }
    UpdateGameInput();
    if (GetRaceState() == 3) {
        DebugPrint("game_loop: The Race is over");
        gRaceRunning = 0;
    } else if (IsRaceAbortRequested()) {
        gRaceRunning = 0;
    }
    if (IsPlayerSnoozing()) {
        DebugPrint("gameloop: player has been snoozing; aborting race");
        FadeOutAndEndRaceIfIdle();
    }
}

void fn_8000BD64(void) {
    lbl_8034F5F8.x = DemoFar;
    lbl_8034F5F8.z = 0.0f;
    lbl_8034F5F8.y = 0.0f;
    lbl_8034F604.x = DemoFar;
    lbl_8034F604.z = 0.0f;
    lbl_8034F604.y = 0.0f;
}

void fn_8000BD98(int frames) {}

int HandleCameraKey(int player, int key, s32* cam) {
    int n;
    int found;
    switch (key) {
    case 0:
        n = gRacingCameraCount;
        found = 0;
        for (int i = 0; i < n; i++) {
            if (*cam == racing_camera_tab[i]) {
                *cam = racing_camera_tab[(i + 1) % n];
                found = 1;
                break;
            }
        }
        if (!found) {
            *cam = racing_camera_tab[0];
        }
        break;
    case kKeyF1:
        *cam = 0;
        return 1;
    case kKeyF2:
        *cam = 1;
        return 1;
    case kKeyF3:
        *cam = 2;
        return 1;
    case kKeyF4:
        *cam = 4;
        return 1;
    case 0x373:
        *cam = 7;
        return 1;
    case kKeyF5:
        *cam = 5;
        return 1;
    case kKeyF6:
        *cam = 6;
        return 1;
    case kKeyF7:
        *cam = 0xA;
        return 1;
    case 0x376:
        *cam = 0x10;
        return 1;
    }
    return 0;
}

int HandlePlayer1CameraKey(int key, s32* cam) { return HandleCameraKey(0, key, cam); }

void RunRace(RaceSetup* rs, GameListener* listener) {
    int terrEdit = fn_80204024();  // terrpick: start in the terrain editor (always 0)
    RaceStandings result;

    gameloop_begin(rs);
    StartPhysicsMode(0x1200, 0);
    if (listener) {
        listener->Begin();
    }
    do {
        do {
            ClearSoundPrimaryOnly();
            gRaceRunning = 1;
            if (!terrEdit) {
                OptDirectToTrack();
            }
            StartPhysicsMode(0x10002, 0);
            int maxFrames = OptProfile() ? 500 : 0;
            int frames = 0;
            fn_8000BD64();
            while (gRaceRunning) {
                game_loop();
                if (gRaceRunning) {
                    DrawRaceFrame();
                }
                frames++;
                if (maxFrames && frames >= maxFrames) {
                    gRaceRunning = 0;
                }
            }
            fn_8000BD98(frames);
            DebugPrint("gameloop: last frames' DMADrawTime: %1.2f", gDMADrawTime);
            gameloop_postrace(&result);
            if (listener) {
                listener->End(&result);
            }
            if (result.finished && !result.aborted) {
                SubmitAwards();
                AchievementsCommitRace();
            } else {
                AchievementsClearRace();
            }
        } while (IsRetryChosen());
        if (IsReplayChosen()) {
            MemAllowWhenDisabled();
            do {
                fn_80009C80();
            } while (TakeReplayRequest());
            MemForbidWhenDisabled();
        }
        StartPhysicsMode(0x1200, 0);
    } while (TakeRestartRequest());
    if (listener) {
        listener->Finish();
    }
    gameloop_end(rs);
}

void RunSoloRace(RaceSetup* rs) {
    RaceSetupData copy;  // no RaceSetup constructor call in retail
    copy = *rs;
    copy.opts.flags = 0;
    copy.opts.flags |= 1;
    copy.cars.count = 1;
    for (int i = 0; i < rs->cars.count; i++) {
        if (rs->cars.defs[i].type == kCarPlayer) {
            copy.cars.defs[0] = rs->cars.defs[i];
        }
    }
    RunRace((RaceSetup*)&copy, NULL);
}

void DrawDemoText(void) {
    PlainValMatrix cam;
    ResetTransformMatrix(&cam);
    SetRenderCamera(&cam);
    SetupCameraProjection(DemoNear, DemoFar, DemoFov[0]);
    DrawColoredTextWithShadow(0xFFFFFF00, 9, "DEMO", DemoNear, -270.0f, -180.0f);
    FlushDashDrawing();
    ResetTevAlpha();
}

void SetRacingCamera(s32 cam, int player) {
    if (player == -1) {
        for (int i = 0; i < 4; i++) {
            SetRacingCamera(cam, i);
        }
    } else {
        ViewCam* c = &gRacingCams[player];
        c->next = cam;
    }
}

const char* GetGameModeName(void) {
    switch (gGameModeIndex) {
    case kModeRace:
        return "Off";
    case kModeTune:
        return "Special";
    case kModeGarageTweaks:
        return "Garage";
    }
    return "Unknown";
}

void NextEditMode(void) {
    switch (gGameModeIndex) {
    case kModeRace:
        gGameModeIndex = kModeGarageTweaks;
        break;
    case kModeGarageTweaks:
        gGameModeIndex = kModeTune;
        break;
    case kModeTune:
    default:
        gGameModeIndex = kModeRace;
        break;
    }
}

void PrevEditMode(void) {
    switch (gGameModeIndex) {
    case kModeRace:
        gGameModeIndex = kModeTune;
        break;
    case kModeTune:
        gGameModeIndex = kModeGarageTweaks;
        break;
    case kModeGarageTweaks:
    default:
        gGameModeIndex = kModeRace;
        break;
    }
}
