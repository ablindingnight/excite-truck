// Main-mode startup: brings up the subsystems and enters the demo or E3 demo flow.
// RunFrontEnd loads the save file (MemCardSystemLoad), sets up the front-end options and calls MenuDoDemo
// (the real main menu, in popwarn.cpp) or the E3 kiosk loop ("mmain: e3 demo mode!").
// Talks to: popwarn, mcsys, eventpath, eve.
#include "game/eventq.h"
#include "game/common.h"
#include "game/mmain.h"
#include "game/popwarn.h"
#include "game/controls.h"
#include "game/eventpath.h"
#include "game/eve.h"
#include "game/mcsys.h"
#include "game/joy.h"
#include "game/keybd.h"
#include "game/cmdline.h"
#include "game/movieinfo.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/sysupdate.h"



// Calls the two empty memory card setup hooks, then attempts to load the save file.
void LoadMemoryCardSystem(void) {
    MemCardSystemPrepare();
    OnLoadMemoryCardSystem(1);
    MemCardSystemLoad();
}

// Loads the save file, resets all controls and sets up the driving options.
void InitFrontEndOptions(void) {
    LoadMemoryCardSystem();
    ResetAllControls();
    InitDrivingOptions();
}

// Calls DebugPrint with the demo mode message and then runs MenuDoDemo.
void HandleDemoMode(void) {
    DebugPrint("mmain: demo mode!");
    MenuDoDemo();
}

// The E3 kiosk flow: loads the demo events, runs the attract loop, then restores the arcade events.
void InitDemoMode(void) {
    DebugPrint("mmain: e3 demo mode!");
    UnloadEves();
    LoadDemoEves();
    HandleKioskAttractLoop();
    UnloadEves();
    LoadArcadeEves();
}

// Starts on input channel 0 with the key and event queues cleared, sets up the options, loads all slot paths and
// clears a pending race abort, then runs the E3 demo (with that switch) or the normal demo menu, and unloads the slot
// paths and the single movie.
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
