// HOME button menu (0x802EC4BC-0x802ECCE4): loads the HOME menu files for the console language, opens the
// menu on request (stopping rumble), runs and draws it each frame, acts on its result (return to menu or
// reset) and blocks the game loop while it is up. Names are guesses apart from the strings.
// Loads "homeBtn.arc". Talks to: kernel, gx, file, rjoy, spu, sysconfig.
#include "game/common.h"
#include "game/moduletag.h"
#include <revolution/GX/GXAttr.h>
#include <revolution/GX/GXLight.h>
#include <revolution/GX/GXPixel.h>
#include <revolution/GX/GXTev.h>
#include <revolution/GX/GXTransform.h>
#include <revolution/MTX/mtx44.h>

extern "C" {
void* memset(void* dst, int c, size_t n);
int SafeSprintf(char* dst, int n, const char* fmt, ...);
void DebugPrint(const char* fmt, ...);
void GamePanic(const char* fmt, ...);  // fatal
int GetSystemAspectRatio(void);                   // aspect
int LoadFileWithName(const char* path);       // open
u32 GetFileSize(int fd);                 // size
void ReadFileBuffer(int fd, void* buf, u32 n);
void FileClose(int* fd);
void SetMemAlignment(int align);
void UseMem2ForNextAlloc(void);
u8 SCGetLanguage(void);
int IsDiscErrorActive(void);
s32 GetMilliseconds(void);
void* GetRemoteKpadStatus(int i);  // KPAD status
void UpdateWpadSettings(void);
void UpdateRumbleAllowed(void);
void SpuResetRemoteVolumes(void);
void ResetSystem(int mode);
void WPADControlMotor(s32 chan, u32 cmd);
void* GetGxRenderMode(void);  // render mode
void ResetGxState(void);
void BeginGxFrame(void);
void ClearGxScreen(u32 color, int a);
void DrawColVtxTriangles(int a, int b, int c, int d);
void FinishGxFrame(void);
void ResetGraphicsState(void);
void KeepSystemAlive(void);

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
int LoadingFrame(void);

void* operator new[](size_t size, const char* name);
void operator delete[](void* p);

struct HBMDataInfo {
    void* layoutBuf;    // offset 0x0
    void* spkSeBuf;     // offset 0x4
    void* msgBuf;       // offset 0x8
    void* configBuf;    // offset 0xC
    void* mem;          // offset 0x10
    void* soundCallback;  // offset 0x14
    s32 backFlag;       // offset 0x18
    s32 region;         // offset 0x1C
    s32 cursor;         // offset 0x20
    u32 memSize;        // offset 0x24
    f32 frameDelta;     // offset 0x28
    f32 adjustX;        // offset 0x2C
    f32 adjustY;        // offset 0x30
    void* allocator;    // offset 0x34
};

struct HBMController {
    void* kpad;      // offset 0x0
    f32 x;           // offset 0x4
    f32 y;           // offset 0x8
    u32 devType;     // offset 0xC
};

struct RenderMode {
    u32 tvMode;      // offset 0x0
    u16 fbWidth;     // offset 0x4
    u16 efbHeight;   // offset 0x6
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

extern "C" {

bool IsSystemWidescreen(void) { return GetSystemAspectRatio() == 1; }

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

// Only their strings survive in the game.
void HomeSoundCallback(int ev) { DebugPrint("homebtn: sound_callback(%d)\n", ev); }

void HomeEventCallback(int a, int b) { DebugPrint("homebtn: event_callback(%d, %d)\n", a, b); }

static inline void InitFastCast(void) {
#ifdef __MWERKS__
    asm {
        li r3, 4
        oris r3, r3, 4
        mtspr 0x392, r3
        li r3, 5
        oris r3, r3, 5
        mtspr 0x393, r3
        li r3, 6
        oris r3, r3, 6
        mtspr 0x394, r3
        li r3, 7
        oris r3, r3, 7
        mtspr 0x395, r3
    }
#endif
}

void InitializeHomeButtonMenu(void) {
    gUIActive = 0;
    gHomeMenuRequested = 0;
    InitFastCast();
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

void HandleHomeButtonActivation(void) {
    if (!gHomeMenuReady) {
        return;
    }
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
    if (gHomeMenuShowing) {
        for (int i = 0; i < 4; i++) {
            gHomeButtonControllers[i].kpad = GetRemoteKpadStatus(i);
        }
        if (HBMCalc(gHomeButtonControllers) >= 0) {
            UpdateWpadSettings();
            UpdateRumbleAllowed();
            SpuResetRemoteVolumes();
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

void DrawHomeMenu(void) {
    if (!gHomeMenuShowing) {
        return;
    }
    GXClearVtxDesc();
    GXSetVtxAttrFmt((GXVtxFmt)4, (GXAttr)9, (GXCompCnt)0, (GXCompType)4, 0);
    GXSetVtxAttrFmt((GXVtxFmt)4, (GXAttr)11, (GXCompCnt)0, (GXCompType)1, 0);
    GXSetVtxDesc((GXAttr)9, (GXAttrType)1);
    GXSetVtxDesc((GXAttr)11, (GXAttrType)1);
    RenderMode* rm = (RenderMode*)GetGxRenderMode();
    GXSetViewport(0.0f, 0.0f, rm->fbWidth, rm->efbHeight, 0.0f, 1.0f);
    GXSetScissor(0, 0, rm->fbWidth, rm->efbHeight);
    GXSetNumChans(1);
    GXSetNumTexGens(0);
    GXSetNumTevStages(1);
    GXSetTevOrder((GXTevStageID)0, (GXTexCoordID)0xFF, (GXTexMapID)0xFF, (GXChannelID)4);
    GXSetTevOp((GXTevStageID)0, (GXTevMode)4);
    GXSetBlendMode((GXBlendMode)0, (GXBlendFactor)0, (GXBlendFactor)0, (GXLogicOp)0);
    GXSetZMode((GXBool)1, (GXCompare)3, (GXBool)1);
    GXSetCurrentMtx(3);
    f32 m[4][4];
    if (IsSystemWidescreen()) {
        C_MTXOrtho(m, 228.0f, -228.0f, -416.0f, 416.0f, 0.0f, 500.0f);
    } else {
        C_MTXOrtho(m, 228.0f, -228.0f, -304.0f, 304.0f, 0.0f, 500.0f);
    }
    GXSetProjection(m, (GXProjectionType)1);
    if (gHomeMenuShowing) {
        HBMDraw();
    }
    ResetGxState();
}

void RequestHomeMenu(void) {
    if (!gHomeMenuShowing) {
        gHomeMenuRequested = 1;
    }
}

int IsHomeButtonActive(void) { return gHomeMenuShowing; }

void SetUIActive(u8 idle) { gUIActive = idle; }

void DrawBlackFrame(void) {
    if (!LoadingFrame()) {
        BeginGxFrame();
        ClearGxScreen(0xFF000000, 1);
        DrawColVtxTriangles(0, 0, 0, 0);
        FinishGxFrame();
        ResetGraphicsState();
    }
}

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

}  // extern "C"
