// Wii HOME Menu (HBM). Kernel startup loads the console language's homeBtn archive and the menu's text and
// sounds. A new HOME press on any of four remotes asks to open it (rjoy.cpp). A disc error drops the request.
// 1. At opening stop all four motors, start menu sound and set widescreen from the Wii. While open, remote
//    polls feed HBMCalc the four channels. FinishGxFrame draws the menu over the current frame.
// 2. If the UI or world was active at opening, frames continue. UI time steps are zero. On the race screen
//    (Excite Race, Challenge, Versus and Tutorial), gameloop.cpp requests pause on opening and resume on closing
//    if neither the pause menu nor a popup is active. On closing HOME during replay, replay.cpp requests
//    resume only if physics was unpaused when it saw HOME open.
// 3. Otherwise, for example during a race load, RunHomeMenu waits for HOME to close. It draws the loading
//    screen, LOADING text or a black background and keeps the background tasks running to read the remotes.
// 4. When HBMCalc finishes, refresh rumble and speaker settings. Menu choice 1 asks for the Wii Menu, 2 for
//    a restart (ResetSystem in kernel.cpp). On return free the menu sound and clear the showing flag.
// Unused: the game never registers the two routines for HOME sound and event notifications. Shutdown would
// check eight empty entries for leftover registrations. The title screen loop never ends, so that check never runs.
// Talks to: kernel, sysupdate, gx, file, rjoy, loading, spu, sysconfig.
#include "game/drsurf.h"
#include "game/spu.h"
#include "game/rjoy.h"

struct KPADStatus;
#include "game/loading.h"
#include <string.h>
#include "game/common.h"
#include "game/sysupdate.h"
#include "game/file.h"
#include "game/kernel.h"
#include "game/mem.h"
#include "game/discerr.h"
#include "game/homebtn.h"
#include "game/gx.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include <revolution/OS/OSFastCast.h>
#include <revolution/GX/GXAttr.h>
#include <revolution/GX/GXFrameBuf.h>
#include <revolution/GX/GXLight.h>
#include <revolution/GX/GXPixel.h>
#include <revolution/GX/GXTev.h>
#include <revolution/GX/GXTransform.h>
#include <revolution/MTX/mtx44.h>
#include "game/sysconfig.h"

extern "C" {
u8 SCGetLanguage(void);
  // KPAD status
void WPADControlMotor(s32 chan, u32 cmd);
  // render mode

struct TVtx;

void HBMCreate(void* info);
void HBMDelete(void);
void HBMInit(void);
int HBMCalc(void* con);
void HBMDraw(void);
int HBMGetSelectBtnNum(void);
int HBMIsReassignedControllers(void);
void HBMDeleteSound(void);
void HBMUpdateSound(void);

}

void HBMCreateSound(const char* file, void* buf, u32 size);
void HBMSetAdjustFlag(bool on);


struct HBMDataInfo {
    // The layout archive picked by language; the HOME menu library reads all these.
    void* layoutBuf;    // offset 0x0
    // SpeakerSe.arc, the remote speaker sounds.
    void* spkSeBuf;     // offset 0x4
    // home.csv.
    void* msgBuf;       // offset 0x8
    // config.tx_.
    void* configBuf;    // offset 0xC
    // The library's work memory, memSize (0x80000) bytes.
    void* mem;          // offset 0x10
    // Always 0: no sound callback.
    void* soundCallback;  // offset 0x14
    // Always 0.
    s32 backFlag;       // offset 0x18
    // Console language from SCGetLanguage, reset to 0 if outside 0 to 6. Selects the layout archive.
    s32 region;         // offset 0x1C
    // Always 0.
    s32 cursor;         // offset 0x20
    u32 memSize;        // offset 0x24
    // Always 2.0.
    f32 frameDelta;     // offset 0x28
    // Widescreen adjust factors, 832/608 and 1 (see HBMSetAdjustFlag).
    f32 adjustX;        // offset 0x2C
    f32 adjustY;        // offset 0x30
    // Never set, so NULL.
    void* allocator;    // offset 0x34
};

struct HBMController {
    // Remote i's KPAD status, refreshed before HBMCalc.
    KPADStatus* kpad;    // offset 0x0
    // x and y are only ever set 0 here; HBMCalc gets the array.
    f32 x;           // offset 0x4
    f32 y;           // offset 0x8
    // Only ever set 0 here; HBMCalc gets the array.
    u32 devType;     // offset 0xC
};

static u8* gHomeMenuSoundHeap;    // sound heap
static void* gHomeMenuSoundArchive;  // sound archive
static u8 gHomeMenuShowing;     // menu showing
static u8 gUIActive;     // UI or world up; without it the home menu opens in kernel-idle mode
static u8 gHomeMenuRequested;     // requested
static u8 gHomeButtonKernelIdle;     // modal
static u8 gHomeMenuReady;     // ready
static u8 gHomeMenuInLoop;     // in modal loop
static HBMDataInfo gHomeButtonData;
static HBMController gHomeButtonControllers[4];
static void* gHomeButtonCallbacks[8];  // callbacks

// Whether the console's aspect ratio setting is 1 (widescreen).
bool IsSystemWidescreen(void) { return GetSystemAspectRatio() == 1; }

// Reads the whole file homeButton2/<name> into a new buffer; a file that cannot be opened is a fatal error.
void* LoadHomeButtonFile(const char* name) {
    char path[0x40];
    SafeSprintf(path, sizeof(path), "homeButton2/%s", name);
    int fd = LoadFileWithName(path);
    if (fd == -1) {
        GamePanic("homebtn: can't open %s", path);
    }
    u32 size = GetFileSize(fd);
    SetMemAlignment(0x20);
#ifdef __MWERKS__
    u8* buf = new ("homeFile") u8[size];
    ReadFileBuffer(fd, buf, size);
#else
    // PORT: home.csv (UTF-16) has no terminator and the HOME menu walks it to a zero character: end it in the buffer.
    u8* buf = new ("homeFile") u8[size + 2];
    ReadFileBuffer(fd, buf, size);
    buf[size] = buf[size + 1] = 0;
#endif
    FileClose(&fd);
    return buf;
}

// The layout archive for the console language: 0 homeBtn.arc, then _ENG, _GER, _FRA, _SPA, _ITA and _NED for 1 to 6;
// any other value is set to 0.
const char* GetHomeButtonArchiveName(void) {
    switch (gHomeButtonData.region) {
    default:
        gHomeButtonData.region = 0;
    case 0:
        return "homeBtn.arc";
    case 1:
        return "homeBtn_ENG.arc";
    case 2:
        return "homeBtn_GER.arc";
    case 3:
        return "homeBtn_FRA.arc";
    case 4:
        return "homeBtn_SPA.arc";
    case 5:
        return "homeBtn_ITA.arc";
    case 6:
        return "homeBtn_NED.arc";
    }
}

// Unused: soundCallback is null. The debug print would be silent.
void HomeSoundCallback(int ev) { DebugPrint("homebtn: sound_callback(%d)\n", ev); }

// Unused: never installed. The debug print would be silent.
void HomeEventCallback(int a, int b) { DebugPrint("homebtn: event_callback(%d, %d)\n", a, b); }

// Loads the layout archive for the console language, SpeakerSe.arc, home.csv, config.tx_ and the sound archive
// HomeButtonSe.brsar, gives the menu 0x80000 bytes and a 0x19000 byte sound heap, creates it and marks it ready.
void InitializeHomeButtonMenu(void) {
    gUIActive = 0;
    gHomeMenuRequested = 0;
    OSInitFastCast();
    for (int i = 0; i < 4; i++) {
        gHomeButtonControllers[i].x = 0.0f;
        gHomeButtonControllers[i].y = 0.0f;
        gHomeButtonControllers[i].devType = 0;
    }
    SetMemAlignment(0x20);
    gHomeButtonData.mem = new ("homemem") u8[0x80000];
    memset(gHomeButtonData.mem, 0, 0x80000);
    gHomeButtonData.memSize = 0x80000;
    gHomeButtonData.region = SCGetLanguage();
    gHomeButtonData.layoutBuf = LoadHomeButtonFile(GetHomeButtonArchiveName());
    gHomeButtonData.spkSeBuf = LoadHomeButtonFile("SpeakerSe.arc");
    gHomeButtonData.msgBuf = LoadHomeButtonFile("home.csv");
    gHomeButtonData.configBuf = LoadHomeButtonFile("config.tx_");
    gHomeButtonData.soundCallback = 0;
    gHomeButtonData.backFlag = 0;
    gHomeButtonData.cursor = 0;
    gHomeButtonData.adjustX = 832.0f / 608.0f;
    gHomeButtonData.adjustY = 1.0f;
    gHomeButtonData.frameDelta = 2.0f;
    SetMemAlignment(0x20);
    UseMem2ForNextAlloc();
    gHomeMenuSoundHeap = new ("home_snd") u8[0x19000];
    memset(gHomeMenuSoundHeap, 0, 0x19000);
    gHomeMenuSoundArchive = LoadHomeButtonFile("HomeButtonSe.brsar");
    HBMCreate(&gHomeButtonData);
    gHomeMenuReady = 1;
}

// Clear ready, delete the menu, check the callback slots (never filled) and free the buffers.
void CleanupHomeButtonResources(void) {
    gHomeMenuReady = 0;
    HBMDelete();
    for (int i = 0; i < 8; i++) {
        if (gHomeButtonCallbacks[i]) {
            GamePanic("homebtn: callback %p never removed", gHomeButtonCallbacks[i]);
        }
    }
    delete[] (u8*)gHomeButtonData.mem;
    delete[] (u8*)gHomeButtonData.layoutBuf;
    if (gHomeButtonData.spkSeBuf) {
        delete[] (u8*)gHomeButtonData.spkSeBuf;
    }
    delete[] (u8*)gHomeButtonData.msgBuf;
    delete[] (u8*)gHomeButtonData.configBuf;
    if (gHomeMenuSoundHeap) {
        delete[] gHomeMenuSoundHeap;
    }
    if (gHomeMenuSoundArchive) {
        delete[] (u8*)gHomeMenuSoundArchive;
    }
}

// UpdateRemoteControllerStatus calls this after polling. Once ready, consume a pending request even on a disc
// error (skip opening then). While showing, run HBMCalc and update sound if still open.
void HandleHomeButtonActivation(void) {
    if (!gHomeMenuReady) {
        return;
    }
    // On request (unless a disc error is active): mark the menu showing, stop all 4 rumble motors, create the HOME
    // menu sound, HBMInit and set its widescreen flag.
    if (gHomeMenuRequested) {
        gHomeMenuRequested = 0;
        if (!IsDiscErrorActive()) {
            bool modal = !gUIActive;
            gHomeButtonKernelIdle = modal;
            DebugPrint("homebtn: activating home button in %s mode", modal ? "kernel-idle" : "normal");
            gHomeMenuShowing = 1;
            for (int i = 0; i < 4; i++) {
                WPADControlMotor(i, 0);
            }
            HBMCreateSound((const char*)gHomeMenuSoundArchive, gHomeMenuSoundHeap, 0x19000);
            HBMInit();
            HBMSetAdjustFlag(IsSystemWidescreen());
        }
    }
    GetMilliseconds();
    // At a nonnegative result refresh controller settings, then use HBMGetSelectBtnNum, not remote button numbers.
    // Choice 1 requests the Wii Menu and 2 a restart. If control returns here, release sound and close.
    if (gHomeMenuShowing) {
        for (int i = 0; i < 4; i++) {
            gHomeButtonControllers[i].kpad = GetRemoteKpadStatus(i);
        }
        if (HBMCalc(gHomeButtonControllers) >= 0) {
            UpdateWpadSettings();
            UpdateRumbleAllowed();
            SpuApplySpeakerVolume();
            DebugPrint("homebtn: leaving home menu");
            DebugPrint("Select Btn:%d", HBMGetSelectBtnNum());
            DebugPrint("Reassigned:%d", HBMIsReassignedControllers());
            switch (HBMGetSelectBtnNum()) {
            case 1:
                DebugPrint("homebtn: return to console menu");
                ResetSystem(1);
                break;
            case 2:
                DebugPrint("homebtn: resetting");
                ResetSystem(0);
                break;
            }
            HBMDeleteSound();
            gHomeMenuShowing = 0;
        }
        if (gHomeMenuShowing) {
            HBMUpdateSound();
        }
    }
}

// When the menu is showing: sets up flat colour drawing with the viewport and scissor of fbWidth by efbHeight and an
// orthographic view 832 wide for widescreen (608 otherwise) by 456 high, and draws the menu.
void DrawHomeMenu(void) {
    if (!gHomeMenuShowing) {
        return;
    }
    GXClearVtxDesc();
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_POS, GX_POS_XY, GX_F32, 0);
    GXSetVtxAttrFmt(GX_VTXFMT4, GX_VA_CLR0, GX_CLR_RGB, GX_RGB8, 0);
    GXSetVtxDesc(GX_VA_POS, GX_DIRECT);
    GXSetVtxDesc(GX_VA_CLR0, GX_DIRECT);
    GXRenderModeObj* rm = GetGxRenderMode();
    GXSetViewport(0.0f, 0.0f, rm->fbWidth, rm->efbHeight, 0.0f, 1.0f);
    GXSetScissor(0, 0, rm->fbWidth, rm->efbHeight);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOrder(GX_TEVSTAGE0, GX_TEXCOORD_NULL, GX_TEXMAP_NULL, GX_COLOR0A0);
    GXSetTevOp(GX_TEVSTAGE0, GX_PASSCLR);
    GXSetBlendMode(GX_BM_NONE, GX_BL_ZERO, GX_BL_ZERO, GX_LO_CLEAR);
    GXSetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GXSetCurrentMtx(GX_PNMTX1);
    f32 m[4][4];
    if (IsSystemWidescreen()) {
        C_MTXOrtho(m, 228.0f, -228.0f, -416.0f, 416.0f, 0.0f, 500.0f);
    } else {
        C_MTXOrtho(m, 228.0f, -228.0f, -304.0f, 304.0f, 0.0f, 500.0f);
    }
    GXSetProjection(m, GX_ORTHOGRAPHIC);
    if (gHomeMenuShowing) {
        HBMDraw();
    }
    ResetGxState();
}

// Queue a request unless already showing. InitializeHomeButtonMenu clears any request from earlier startup polls.
// Once ready, HandleHomeButtonActivation takes the request even if a disc error prevents opening.
void RequestHomeMenu(void) {
    if (!gHomeMenuShowing) {
        gHomeMenuRequested = 1;
    }
}

// Whether the menu is showing.
int IsHomeButtonActive(void) { return gHomeMenuShowing; }

// UI and world startup pass 1, teardown passes 0. Opening HOME takes a snapshot to choose whether to wait.
void SetUIActive(u8 idle) { gUIActive = idle; }

// LoadingFrame draws the loading screen or just LOADING. When it draws neither, supply a black background.
void DrawBlackFrame(void) {
    if (!LoadingFrame()) {
        BeginGxFrame();
        ClearGxScreen(0xFF000000, 1);
        DrawColVtxTriangles(0, 0, 0, 0);
        FinishGxFrame();
        ResetGraphicsState();
    }
}

// Only an opening outside the UI and world makes this wait. KeepSystemAlive calls back here (guarded) and
// services background tasks. Draw one more frame after closing, then clear the wait flag.
void RunHomeMenu(void) {
    if (gHomeMenuInLoop) {
        return;
    }
    gHomeMenuInLoop = 1;
    if (gHomeButtonKernelIdle) {
        while (gHomeMenuShowing) {
            DrawBlackFrame();
            KeepSystemAlive();
        }
        DrawBlackFrame();
        gHomeButtonKernelIdle = 0;
    }
    gHomeMenuInLoop = 0;
}
