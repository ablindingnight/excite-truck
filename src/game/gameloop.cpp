// Main game loop: the table of game modes (draw / key / update / enter /
// leave hooks), mode switching, key routing, per-viewport racing cameras, the idle timeout and the
// race run loop with its post-race bookkeeping. "gameloop" strings name the unit.
// RunRace has the retry, replay and restart loops; game_loop is one frame of update and DrawRaceFrame
// draws it. The 25-entry screen-mode table (gGameModeTable, SetGameMode) is unrelated to the GameMode
// race-rules class.
// Talks to: world, physics, overlay, escape, awards, cammgr, voldash, tedash and the other debug dashes.
#include "game/aistub.h"
#include "game/prof.h"
#include "game/voldash.h"
#include "game/overlay.h"
#include "game/trackmusic.h"
#include "game/terrpick.h"
#include "game/amaster.h"
#include "game/achieve.h"
#include "game/dashhelper.h"
#include "game/sound.h"
#include "game/deity.h"
#include "game/tutorial.h"
#include "game/awards.h"
#include "game/popup.h"
#include "game/sysupdate.h"
#include "game/recordmgr.h"
#include "game/tedash.h"
#include "game/ovlayout.h"
#include "game/replay.h"
#include "game/crashmode.h"
#include "game/artanim.h"
#include "game/garagetweak.h"
#include "game/dbglod.h"

// Address-only name kept private until the function has a proven role.
#include "game/carbody.h"
#include "game/uitext.h"
#include "game/tunedash.h"
#include "game/interlude.h"
#include <string.h>
#include "game/common.h"
#include "game/raceload.h"
#include "game/uidraw.h"
#include "game/res.h"
#include "game/league.h"
#include "game/cammgr.h"
#include "game/physics.h"
#include "game/options.h"
#include "game/keybd.h"
#include "game/gameloop.h"
#include "game/stub16.h"
#include "game/vidsetup.h"
#include "game/cmdline.h"
#include "game/kernel.h"
#include "game/mem.h"
#include "game/loading.h"
#include "game/escape.h"
#include "game/homebtn.h"
#include "game/world.h"
#include "game/gx.h"
#include "game/mrender.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/racesetup.h"
#include "game/carinfo.h"
#include "game/joy.h"
#include "game/gtext.h"

const f32 DemoNear = 1;
const f32 DemoFar = 1000;
static const f32 DemoFov[] = {82.5f * (M_PI / 180.0f)};

// Each gGameModeTable entry holds draw, key, update, enter and leave callbacks. The separate GameMode
// class in gamemode.h already uses the shorter name.
struct GameModeEntry {
    void (*draw)(void);         // offset 0x0
    // Returns nonzero when it used the key.
    int (*handleKey)(int key);  // offset 0x4
    void (*update)(void);       // offset 0x8
    void (*enter)(void);        // offset 0xC
    void (*leave)(void);        // offset 0x10
};

// Unit-local (port ODR: other units define a different ViewCam).
namespace {
struct ViewCam {
    // Camera mode of this viewport, kept between races in the option "last_race_cam".
    s32 cam;       // offset 0x0
    // Camera mode to use for the next frame instead of cam (SetRacingCamera); 0x22 for none.
    s32 next;  // offset 0x4
};
}  // namespace

#include "game/raceresultentry.h"

#include "game/gamelistener.h"
#include "game/cartypes.h"
#include "game/keycode.h"
#include "game/sounddash.h"
#include "game/splitscr.h"
#include "game/spubank.h"
#include "game/stub12.h"
#include "game/stub6.h"

int HandleTedashKey(int key);


void Mode23Draw(void);
int Mode23Key(int key);
void Mode23Update(void);
void Mode23Enter(void);
void Mode23Leave(void);
void DrawTuneMode(void);
int HandleTuneModeKey(int key);
void Mode6Draw(void);
int Mode6Key(int key);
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
    {DrawClearDashMode, NULL, NULL, NULL, NULL},
    {Mode6Draw, Mode6Key, NULL, NULL, NULL},
    {DeityModeDraw, DeityModeKey, NULL, NULL, NULL},
    {ProfModeDraw, ProfModeKey, NULL, NULL, NULL},
    {CarBodyModeDraw, CarBodyModeKey, NULL, NULL, NULL},
    {DrawSoundDashMenu, HandleSoundControlInput, NULL, NULL, NULL},
    {Mode11Draw, Mode11Key, NULL, NULL, NULL},
    {DrawDemoText, NULL, NULL, NULL, NULL},
    {TerrEditModeDraw, TerrEditModeKey, TerrEditModeUpdate, TerrEditModeEnter, TerrEditModeLeave},
    {DrawInterludeEditor, HandleInterludeKey, NULL, NULL, NULL},
    {DrawArenaPage, HandleArenaPageKey, UpdateArenaPage, EnterArenaPage, LeaveArenaPage},
    {DrawArtAnimViewer, HandleArtTimingKey, NULL, NULL, NULL},
    {Stub16ModeDraw, NULL, NULL, NULL, NULL},
    {DrawVolumeDash, HandleVolumeDashKey, UpdateVolumeDash, OpenVolumeDash, CloseVolumeDash},
    {DrawTuneMode, HandleTuneModeKey, NULL, EnterTuneDash, NULL},
    {DrawGarageTweaks, HandleGarageInput, NULL, ResetTweakFadeTimer, LeaveGarageTweaks},
    {DrawTedash, HandleTedashKey, UpdateTedash, EnterTedash, LeaveTedash},
    {OvEditModeDraw, OvEditModeKey, OvEditModeUpdate, OvEditModeEnter, OvEditModeLeave},
    {Mode23Draw, Mode23Key, Mode23Update, Mode23Enter, Mode23Leave},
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
ValVec3 lbl_8034F5F8;  // written, never read
ValVec3 lbl_8034F604;  // written, never read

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

// Unused mode 23 draw hook. It submits no overlay graphics.
void Mode23Draw(void) {}

// Unused mode 23 key handler. Would pass every key on to the common race controls.
int Mode23Key(int key) { return 0; }

// Unused per-frame hook for mode 23. It changes no race state.
void Mode23Update(void) {}

// Unused entry hook for mode 23. It initializes no mode data.
void Mode23Enter(void) {}

// Unused exit hook for mode 23. It has no state to restore when switching modes.
void Mode23Leave(void) {}

// Unused tune mode. Draws the tune dash, then the race overlay if the dash reported inactive.
void DrawTuneMode(void) {
    if (!DrawTuneDash()) {
        DrawRaceOverlay();
    }
}

// Returns 1 if HandleTuneInput handles the key. Otherwise returns HandleRaceOverlayKey's result.
int HandleTuneModeKey(int key) {
    if (HandleTuneInput(key)) {
        return 1;
    }
    return HandleRaceOverlayKey(key);
}

// Empty draw hook for the unreachable table entry 6, separate from the similarly named stub at index 3.
void Mode6Draw(void) {}

// Unused key hook at mode index 6. Always reports the key unhandled.
int Mode6Key(int key) { return 0; }

// False for the race, escape menu and volume dash modes; the draw of every other mode is bracketed by
// SwapTextDrawState(0) and a restore, which do nothing.
int ShouldSaveTextStateForDraw(void) {
    switch (gCurrentGameMode - gGameModeTable) {
    case kModeRace:
    case kModeEscapeMenu:
    case kModeVolumeDash:
        return 0;
    }
    return 1;
}

// True for the escape menu, volume dash and track music modes, which take keys only from gModeOwnerPad (set in
// SetGameMode from the last key channel, or to the missing pad).
int GameModeRestrictsInputToOwner(void) {
    switch (gCurrentGameMode - gGameModeTable) {
    case kModeEscapeMenu:
    case kModeVolumeDash:
    case kModeTrackMusic:
        return 1;
    }
    return 0;
}

// Leaves the current mode, enters the new one and remembers the last pad that pressed a key as its owner.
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

// Passes the pause switch to bank modes 0 and 1 in order. The null stream bank ignores both calls.
void SetBankVolumesForPause(int x) {
    for (int i = 0; i < 2; i++) {
        SpuSetBankPauseVolume(i, x);
    }
}

// Resets the race overlays and player displays when the world serial changes during a race.
void OnWorldResetOverlays(void) { ResetRaceOverlays(); }

// True if cam is in racing_camera_tab.
int IsRacingCamera(s32 cam) {
    for (int i = 0; i < gRacingCameraCount; i++) {
        if (cam == racing_camera_tab[i]) {
            return 1;
        }
    }
    return 0;
}

// Makes mode 4 the only entry in the racing camera list, regardless of the flags.
void InitRacingCameras(u32 flags) {
    racing_camera_tab[0] = 4;
    gRacingCameraCount = 1;
}

// Starts a race: the world, the overlays and menus, then each of the 4 viewports gets its last used racing camera
// (reset to the first in the table if out of range or not allowed); starts in race mode.
void gameloop_begin(RaceSetup* setup) {
    ViewCam* view_cam;
    int i;

    gLastInputTime = 0;
    gConsecutiveRaces = 0;
    int terrEdit = IsTerrainEditMode();  // terrpick: start in the terrain editor (always 0)
    gGameModeIndex = kModeRace;
    BeginWorld(setup);
    SetWorldCallback(OnWorldResetOverlays, "gameloop");
    WaitForResourceSet("overlays.res");
    CheckRaceWeather();
    LoadUiFont();
    StartAwardRecordAnimation();
    LoadTutorialAssets();
    LoadSplitScreenCarTexture();
    InitRaceOverlays();
    InitEscapeMenu();
    InitVolumeDash();
    InitTrackMusicDash();
    LoadTedashValues();
    ResumePhysics();
    InitRacingCameras(setup->opts.type);
    for (i = 0; i < 4; i++) {
        view_cam = &gRacingCams[i];
        memset(view_cam, 0, sizeof(*view_cam));
        s32 cam = racing_camera_tab[0];
        SyncOptionInt(i + 12, "last_race_cam", &cam);
        if (cam >= 0x22 || cam < 0) {
            DebugPrint("gameloop_begin: Viewport %d has out-of-range racing cam %d, resetting to racing_camera_tab[0]",
                        i, cam);
            cam = racing_camera_tab[0];
        } else if (!IsRacingCamera(cam)) {
            cam = racing_camera_tab[0];
        }
        view_cam->cam = cam;
        view_cam->next = 0x22;
    }
    gRaceAborted = 0;
    gRaceRunning = 1;
    gCurrentGameMode = NULL;
    SetGameMode(terrEdit ? kModeTerrEdit : kModeRace);
    NetworkRaceBegin();
    MemForbidWhenDisabled();
    ClearSoundPrimaryOnly();
    ResetProf();
    SetScanlineEffect(0);
}

// Saves each viewport's camera as an option, frees the tedash, track music and volume dashes, the escape menu,
// overlays, tutorial assets, award display and UI text, and ends the world.
void gameloop_end(RaceSetup* setup) {
    int i;
    ProfGetMilliseconds();
    MemAllowWhenDisabled();
    NetworkRaceEnd();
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
    EndWorld(setup);
}

// Starts the post-race physics and fills the standings; counts the races run in a row unless this one was aborted.
void gameloop_postrace(RaceStandings* res) {
    int i;
    StartPostRacePhysics(1);
    FinalizeRaceResults();
    if (res) {
        FillRaceStandings(res);
        res->unfinished = gRaceAborted;
        if (!gRaceAborted) {
            gConsecutiveRaces++;
        }
        res->races = gConsecutiveRaces;
        DebugPrint("gameloop_postrace: Player ran %i consecutive races.", gConsecutiveRaces);
        for (i = 0; i < res->count; i++) {
            res->entries[i].driver = GetCarInfo(i)->setup.driver;
        }
    }
}

/* Unused, so the linker strips the function, while the object keeps its string in .data */
static const char* InterludeKey(void) { return "interlude_disabled"; }

// Draws the current mode's overlay.
void DrawActiveGameMode(void) {
    if (gCurrentGameMode->draw) {
        if (ShouldSaveTextStateForDraw()) {
            int saved = SwapTextDrawState(0);
            gCurrentGameMode->draw();
            SwapTextDrawState(saved);
        } else {
            gCurrentGameMode->draw();
        }
    }
}

// Runs the active game mode's draw hook if present, then draws the popup.
void DrawGameModeAndPopup(void) {
    DrawActiveGameMode();
    DrawPopup();
}

// Draws the world with the active mode's overlay (and the popup), the whiteout and letterbox
// bars, the fade, then ends the frame.
void DrawRaceFrame(void) {
    BeginRenderFrame();
    DrawWorld(1, IsPopupActive() ? DrawGameModeAndPopup : DrawActiveGameMode);
    DrawWhiteout();
    DrawLetterboxBars(0);
    if (GetWorldFadeAlpha() && IsLoadingDone()) {
        FillScreen(GetWorldFadeAlpha() << 24);  // alpha in the high byte
    }
    FinishRenderFrame();
    GetViewCount();
    fn_802D08C4(0);
    FinishVideoFrame();
    fn_802D08C4(1);
}

// Returns GetBoolValue for a present key and def for a missing key.
int ValueNode::GetBool(const char* key, int def) {
    if (Has(key)) {
        return GetBoolValue(key);
    }
    return def;
}

// Calls the saved game mode's draw callback if present, even while a menu is active.
void DrawGameMode(void) {
    if (gGameModeTable[gGameModeIndex].draw) {
        gGameModeTable[gGameModeIndex].draw();
    }
}

int HandleVolumeDashChoice(int choice, int key);

// Enters the volume dash and installs its choice handler, drawing the saved mode behind it only for escape entry.
void EnterVolumeDash(u8 replay) {
    gVolumeDashFromEscape = replay;
    SetGameMode(kModeVolumeDash);
    SetVolumeDashCallbacks(HandleVolumeDashChoice, gVolumeDashFromEscape ? DrawGameMode : NULL);
}

// Escape menu choices: 1 restarts the race (the host asks in a network session), 2 opens the volume
// dash, 3 quits the race. A client in a network session asks the host to exit. Returns to the previous
// mode unless the volume dash opened.
int HandleEscapeMenuChoice(int choice) {
    int resume = 1;
    if (!HandleTutorialMenuChoice(choice)) {
        switch (choice) {
        case 0:
            break;
        case 1:
            if (!IsNetworkSessionActive()) {
                RestartPhysics();
            } else if (IsNetworkHost()) {
                NetworkRequestRaceRestart(2);
            } else {
                DebugPrint("gameloop: ignoring mp client 'restart' request");
            }
            DisableHumanAwards();
            AchievementsClearRace();
            break;
        case 3:
            if (!IsNetworkSessionActive()) {
                gRaceRunning = 0;
                gRaceAborted = 1;
            } else if (IsNetworkHost()) {
                gRaceRunning = 0;
            } else {
                NetworkRequestRaceExit();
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

// Back returns to the volume panel and restores its key handler.
// It restores DrawGameMode only when gVolumeDashFromEscape is set.
int HandleTrackMusicChoice(int choice) {
    SetGameMode(kModeVolumeDash);
    SetVolumeDashCallbacks(HandleVolumeDashChoice, gVolumeDashFromEscape ? DrawGameMode : NULL);
    if (choice == 1) {
        return 1;
    }
    return 0;
}

// The volume dash's key callback: X or Enter on row 2 opens the track music dash; S closes the volume dash, back to
// the escape menu if it was opened from there, else to the last mode. The dash ignores the return value.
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

// Routes a key: pads with no driver are dropped, then the popup, then (for restricted modes only the owner pad) the
// mode. Shared keys: Escape opens the escape menu, P toggles pause outside network sessions and the escape menu, Home
// resets the view target, a few keys do nothing (0x60, Enter, ~, PageUp, PageDown, \\), and any other key goes
// to the player 1 camera.
void HandleGameKey(int key, int pad) {
    int player = FindDriverIndex(pad);
    if (player < 0) {
        return;
    }
    if (HandlePopupInput(key)) {
        return;
    }
    if (GameModeRestrictsInputToOwner() && pad != gModeOwnerPad) {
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
        if (!IsEscapeMenuActive() && !GetWorldFadeAlpha() && PlayerOverlayAllowsEscapeMenu(player)) {
            OpenEscapeMenu(HandleEscapeMenuChoice, DrawGameMode, 0);
            SetGameMode(kModeEscapeMenu);
        }
        break;
    case 'P':
    case 'p':
        if (!IsNetworkSessionActive() && !IsEscapeMenuActive()) {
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

// Handles each viewport's button events: type 3 toggles the view mode, type 0 steps to the
// next camera, others go to the overlay.
void DispatchWorldPlayerButtonEvents(void) {
    ViewCam* view_cam;
    int i;
    s32 type;
    for (i = 0; i < GetViewCount(); i++) {
        view_cam = &gRacingCams[i];
        type = 0;
        s32 arg = 0;
        if (PollWorldPlayerButtonEvent(i, &type, &arg)) {
            switch (type) {
            case 3:
                if (GetCarInfo(GetViewTargetCar(i))->params.mode != 3) {
                    if (GetWorldViewMode(i)) {
                        SetWorldViewMode(i, 0);
                    } else {
                        SetWorldViewMode(i, 3);
                    }
                }
                break;
            case 0:
                if (GetCarInfo(GetViewTargetCar(i))->params.mode != 3) {
                    HandleCameraKey(i, 0, &view_cam->cam);
                }
                break;
            default:
                SendOverlayKey(i, type, arg);
                break;
            }
        }
    }
}

// Pauses with the HOME button, opens the missing controller menu, reads player input and keys.
void UpdateGameInput(void) {
    u32 home_active = IsHomeButtonActive();
    if (home_active != gHomeButtonWasActive) {
        gHomeButtonWasActive = home_active;
        if (!IsEscapeMenuActive() && !IsPopupActive() && gCurrentGameMode == gGameModeTable) {
            if (!home_active) {
                ResumePhysics();
                ClearSoundPrimaryOnly();
            } else {
                PausePhysics();
                SetPrimaryOnlyFlag();
            }
        }
    }
    if (!IsHomeButtonActive() && !IsPopupActive() && !IsLoadingWaiting() && TutorialAllowsPause() &&
        !GetWorldFadeAlpha() && gCurrentGameMode == gGameModeTable) {
        int missing_controller = CheckForMissingController();
        if (missing_controller != -1) {
            ShowMissingControllerMenu(HandleEscapeMenuChoice, DrawGameMode, 0);
            SetGameMode(kModeEscapeMenu);
            gModeOwnerPad = missing_controller;
        }
    }
    SetInputChannel(-1);
    ProcessPlayerInput();
    if (!(GetPhysicsFlags() & 0x4000)) {
        DispatchWorldPlayerButtonEvents();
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

// Only in the E3 demo: true after 60000 ms without a button press on any pad.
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

// One frame: sets the viewports' cameras, updates the world and physics, reads input and ends
// the race when it is over or aborted.
void game_loop(void) {
    ViewCam* view_cam;
    int i;
    for (i = 0; i < GetWorldNumPlayers(); i++) {
        view_cam = &gRacingCams[i];
        if (view_cam->next == 0x22) {
            SetCameraNextMode(view_cam->cam, i, 0);
        } else {
            SetCameraNextMode(view_cam->next, i, 0);
            view_cam->next = 0x22;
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

// RunRace initializes both frame vectors to (DemoFar, 0, 0) before entering the race loop.
void ResetRaceFrameStats(void) {
    lbl_8034F5F8.x = DemoFar;
    lbl_8034F5F8.z = 0.0f;
    lbl_8034F5F8.y = 0.0f;
    lbl_8034F604.x = DemoFar;
    lbl_8034F604.z = 0.0f;
    lbl_8034F604.y = 0.0f;
}

// Discards each attempt's loop count before postrace processing. The final iteration counts even if it draws no frame.
void FinishRaceFrameStats(int frames) {}

// Key 0 steps to the next camera in racing_camera_tab; F1 to F7 and two other keys pick a camera directly.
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

// Offers unhandled keys to player one's camera. Pad keys here select no view. Cycling uses a separate path.
int HandlePlayer1CameraKey(int key, s32* cam) { return HandleCameraKey(0, key, cam); }

// Runs a race: the inner loop repeats while a retry is chosen, then a chosen replay is run, and the outer loop
// repeats while a restart is requested. The listener gets Begin once, End after each run and Finish at the end.
void RunRace(RaceSetup* setup, GameListener* listener) {
    int terrEdit = IsTerrainEditMode();  // terrpick: start in the terrain editor (always 0)
    RaceStandings result;

    gameloop_begin(setup);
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
            ResetRaceFrameStats();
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
            FinishRaceFrameStats(frames);
            DebugPrint("gameloop: last frames' DMADrawTime: %1.2f", gDMADrawTime);
            gameloop_postrace(&result);
            if (listener) {
                listener->End(&result);
            }
            if (result.leader_done && !result.unfinished) {
                SubmitAwards();
                AchievementsCommitRace();
            } else {
                AchievementsClearRace();
            }
        } while (IsRetryChosen());
        if (IsReplayChosen()) {
            MemAllowWhenDisabled();
            do {
                ReplayRun();
            } while (TakeReplayRequest());
            MemForbidWhenDisabled();
        }
        StartPhysicsMode(0x1200, 0);
    } while (TakeRestartRequest());
    if (listener) {
        listener->Finish();
    }
    gameloop_end(setup);
}

// Runs a race with only the player's car in it.
void RunSoloRace(RaceSetup* setup) {
    RaceSetupData copy;  // the game calls no RaceSetup constructor here
    copy = *setup;
    copy.opts.flags = 0;
    copy.opts.flags |= 1;
    copy.cars.count = 1;
    for (int i = 0; i < setup->cars.count; i++) {
        if (setup->cars.defs[i].type == kCarPlayer) {
            copy.cars.defs[0] = setup->cars.defs[i];
        }
    }
    RunRace((RaceSetup*)&copy, NULL);
}

// DrawGameMode uses this for the demo text overlay. It sets the
// camera and projection, draws the text and flushes the dash.
void DrawDemoText(void) {
    ValMatrix cam;
    ResetTransformMatrix(&cam);
    SetRenderCamera(&cam);
    SetupCameraProjection(DemoNear, DemoFar, DemoFov[0]);
    DrawColoredTextWithShadow(DemoNear, 0xFFFFFF00, 9, -270.0f, -180.0f, "DEMO");
    FlushDashDrawing();
    ResetTevAlpha();
}

// Sets the camera for the next frame; player -1 means every viewport.
void SetRacingCamera(s32 cam, int player) {
    if (player == -1) {
        for (int i = 0; i < 4; i++) {
            SetRacingCamera(cam, i);
        }
    } else {
        ViewCam* view_cam = &gRacingCams[player];
        view_cam->next = cam;
    }
}

// Supplies the Edit label. Race reads "Off", tuning reads "Special" and
// garage tweaks read "Garage". Other modes read "Unknown".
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

// Steps gGameModeIndex to the next edit mode, race to garage tweaks to tune to race (others to race), without entering
// it; IncreaseVolumeDashValue calls it for row 4, a row the dash's selection never reaches.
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

// Steps gGameModeIndex to the previous edit mode, race to tune to garage tweaks to race (others to race), without
// entering it; DecreaseVolumeDashValue calls it for row 4, a row the dash's selection never reaches.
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
