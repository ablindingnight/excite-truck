// Prepares the title screen, profile selection and main menu.
// The game initially selects the first Wii Remote for menu input, clears queued input and tries to load
// the save file. It then resets the controls and fills in missing driving options.
// The game loads the Excite Race and Challenge event lists for all four profiles.
// Backing out of the main menu returns to profile selection. Backing out of profile selection
// returns to the title screen. The title screen always leads back into the menus, so startup
// never resumes after handing control to the title screen.
// Unused: an E3 startup option would load demo events and run the kiosk instead.
// The game starts without that option.
// Talks to: app, joy, keybd, eventq, mcsys, controls, eventpath, sysupdate, cmdline, popwarn, eve, movieinfo.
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

// Tries to load the save file, then resets the controls and sets up driving options.
void InitFrontEndOptions(void) {
    LoadMemoryCardSystem();
    ResetAllControls();
    InitDrivingOptions();
}

// Enters the title screen and main menu loop.
void HandleDemoMode(void) {
    DebugPrint("mmain: demo mode!");
    MenuDoDemo();
}

// Unused: the E3 startup option would replace the arcade events with demo events,
// run the E3 kiosk and restore the arcade events if the kiosk finished.
void InitDemoMode(void) {
    DebugPrint("mmain: e3 demo mode!");
    UnloadEves();
    LoadDemoEves();
    HandleKioskAttractLoop();
    UnloadEves();
    LoadArcadeEves();
}

// Prepare menu input, load save data if available and prepare the event lists before showing the title screen.
// The game checks for a request to abort a race, but nothing ever makes that request.
// Unused: if the menus finished, the game would free the event lists and unload the most recently
// added movie if one remained.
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
