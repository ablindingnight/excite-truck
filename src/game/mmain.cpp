// Main-mode startup (0x8023B5EC-0x8023B764): brings up the subsystems and enters the demo or E3 demo flow.
// Names are guesses apart from the messages.
// RunFrontEnd loads the save file (MemCardSystemLoad), sets up the front-end options and calls MenuDoDemo
// (the real main menu, in popwarn.cpp) or the E3 kiosk loop ("mmain: e3 demo mode!").
// Talks to: popwarn, mcsys, eventpath, eve.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"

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
int IsRaceAbortRequested(void);  // defined char in unk_80127398.cpp; MWCC callees extend r3, retail callers read it whole
#else
char IsRaceAbortRequested(void);  /* PORT: the definition's width (x86 leaves the upper bits undefined) */
#endif
void ClearRaceAbortRequest(void);
void UnloadAllSlotPaths(void);
void PopSingleMovie(void);
}

void UnloadEves(void);
void LoadDemoEves(void);
void LoadArcadeEves(void);
int OptE3Demo(void);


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
    if (IsRaceAbortRequested()) {
        ClearRaceAbortRequest();
    }
    if (OptE3Demo()) {
        InitDemoMode();
    } else {
        HandleDemoMode();
    }
    UnloadAllSlotPaths();
    PopSingleMovie();
}

}  // extern "C"
