// Main-mode startup (0x8023B5EC-0x8023B764): brings up the subsystems and enters the demo or E3 demo flow.
// Names are guesses apart from the messages.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
void fn_802E712C(void);
void fn_802E6CA4(int a);
void MemCardSystemLoad(void);
void ResetAllControls(void);
void InitDrivingOptions(void);
void MenuDoDemo(void);
void HandleKioskAttractLoop(void);
void SetInputChannel(int a);
void ClearKeyQueue(void);
void ResetEventQueue(void);
void LoadAllSlotPaths(void);
#ifdef __MWERKS__
int fn_8012742C(void);  // defined char in unk_80127398.cpp; MWCC callees extend r3, retail callers read it whole
#else
char fn_8012742C(void);  /* PORT: the definition's width (x86 leaves the upper bits undefined) */
#endif
void fn_80127434(void);
void UnloadAllSlotPaths(void);
void fn_802ECEC0(void);
}

void UnloadEves(void);
void LoadDemoEves(void);
void LoadArcadeEves(void);
int OptE3Demo(void);

static MenuItem lbl_80498758;
u32 lbl_8055F128 = ARGB(0x7F, 0, 0, 0);

extern "C" {

void LoadMemoryCardSystem(void) {
    fn_802E712C();
    fn_802E6CA4(1);
    MemCardSystemLoad();
}

void InitFrontEndOptions(void) {
    LoadMemoryCardSystem();
    ResetAllControls();
    InitDrivingOptions();
}

void HandleDemoMode(void) {
    DebugPrint("mmain: demo mode!");
    MenuDoDemo();
}

void InitDemoMode(void) {
    DebugPrint("mmain: e3 demo mode!");
    UnloadEves();
    LoadDemoEves();
    HandleKioskAttractLoop();
    UnloadEves();
    LoadArcadeEves();
}

void RunFrontEnd(void) {
    SetInputChannel(0);
    ClearKeyQueue();
    ResetEventQueue();
    InitFrontEndOptions();
    LoadAllSlotPaths();
    if (fn_8012742C()) {
        fn_80127434();
    }
    if (OptE3Demo()) {
        InitDemoMode();
    } else {
        HandleDemoMode();
    }
    UnloadAllSlotPaths();
    fn_802ECEC0();
}

}  // extern "C"
