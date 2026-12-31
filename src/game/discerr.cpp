// Disc and reset monitor: watches the DVD drive state and the reset and
// power buttons from the retrace callback, and shows the disc error screens until the problem is
// gone.
// drIdle is the background task.
// Talks to: gx, vidsetup, kernel, joy and rjoy, spu, romfont.
#include "game/vidsetup.h"
#include "game/spu.h"
#include "game/common.h"
#include "game/romfont.h"
#include "game/joy.h"
#include "game/kernel.h"
#include "game/discerr.h"
#include "game/gx.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <revolution/GX/GXTypes.h>
#include <revolution/GX/GXFifo.h>
#include <revolution/DVD/dvd.h>
#include <revolution/OS/OSError.h>
#include <revolution/OS/OSInterrupt.h>
#include <revolution/OS/OSStateTM.h>
#include <revolution/VI/vi.h>
#include "game/rjoy.h"

typedef void (*VIRetraceCallback)(u32 count);
typedef void (*OSStateCallback)(void);

// Screen text for each disc state.
static const char* sDiscStateMessages[] = {
    "No error",
    "Reset",
    "An error has occured.  Turn the power off\nand refer to the Wii Operations Manual\nfor further "
    "instructions.",
    "Please insert the\nExcite Truck\nGame Disc.",
    "The Disc Cover is open.  If you want to\ncontinue the game, please close the Disc Cover.",
    "Please insert the\nExcite Truck Game Disc.",
    "The Game Disc could not be read.  Please\nread the Wii Operations Manual\nfor more information.",
};

u8 gResetRequested;   // reset pending
volatile u8 gGxFrameInProgress;
// gDiscState: the disc error shown (sDiscStateMessages[state] is its message), mapped from
// DVDGetDriveStatus plus the reset button.
enum DiscState {
    kDiscOk = 0,
    kDiscResetRequested = 1,  // reset button released / reset pending
    kDiscFatal = 2,           // DVD_STATE_FATAL
    kDiscNoDisk = 3,          // DVD_STATE_NO_DISK
    kDiscCoverOpen = 4,       // DVD_STATE_COVER_OPENED
    kDiscWrongDisk = 5,       // DVD_STATE_WRONG_DISK_ID
    kDiscRetry = 6            // DVD_STATE_DISK_ERROR (retry)
};
int gDiscState;  // DiscState
u8 gResetButtonHeld;   // reset button held
u8 gPowerButtonPressed;   // power button pressed
int gLastDiscState;  // last reported state
u8 gDiscErrorGxActive;   // private GX active
int gResetRequestCount;  // reset requests

// Reports the power button press to the OS and sets the flag checked by the reset path.
void ReportPowerButtonPress(void) {
    OSReport("POWER BUTTON!\n");
    gPowerButtonPressed = 1;
}

// Post-retrace callback: sets gDiscState from DVDGetDriveStatus or a reset button release (a reset request holds
// unless the drive turns fatal), reports changes, and handles a GX FIFO overflow.
void HandleDVDStatus(u32 count) {
    int wasReset = gDiscState == kDiscResetRequested;
    switch (DVDGetDriveStatus()) {
    case DVD_STATE_IDLE:
        gDiscState = kDiscOk;
        break;
    case DVD_STATE_FATAL:
        gDiscState = kDiscFatal;
        break;
    case DVD_STATE_COVER_OPENED:
        gDiscState = kDiscCoverOpen;
        break;
    case DVD_STATE_WRONG_DISK_ID:
        gDiscState = kDiscWrongDisk;
        break;
    case DVD_STATE_NO_DISK:
        gDiscState = kDiscNoDisk;
        break;
    case DVD_STATE_DISK_ERROR:
        gDiscState = kDiscRetry;
        break;
    }
    if (OSGetResetButtonState()) {
        gResetButtonHeld = 1;
    } else if (gResetButtonHeld) {
        gResetButtonHeld = 0;
        gDiscState = kDiscResetRequested;
    }
    if (wasReset && gDiscState != kDiscFatal) {
        gDiscState = kDiscResetRequested;
    }
    if (gDiscState != gLastDiscState) {
        gLastDiscState = gDiscState;
        OSReport("DVDError: %d\n", gDiscState);
    }
    if (GXGetOverflowCount()) {
        HandleGxFifoOverflow();
    }
}

// Background task: carries out a pending reset or power press, and shows gDiscState's error message while there is
// one (on a private GX if no frame buffer is current); a reset request resets now, or next call mid GX frame.
// The name is the game's: gx.cpp registers it as the background task "drIdle".
void drIdle(void) {
    if (gSpuRefilling) {
        return;
    }
    if (gResetRequested) {
        ResetSystem(0);
        gResetRequested = 0;
    }
    if (gPowerButtonPressed) {
        ResetSystem(2);
    }
    if (gDiscState != kDiscResetRequested) {
        gResetRequestCount = 0;
    }
    for (;;) {
        int state = gDiscState;
        if (state == 0) {
            break;
        }
        if (gPowerButtonPressed) {
            ResetSystem(2);
        }
        if (state == 1) {
            int immediate = gGxFrameInProgress == 0;
            gResetRequestCount++;
            if (immediate) {
                DebugPrint("dr: immediate reset");
                ResetSystem(0);
            } else {
                DebugPrint("dr: reset requested");
                gResetRequested = 1;
            }
            break;
        }
        UpdateMenuJoyPads();
        UpdateSpuVoices();
        UpdateRemoteControllerStatus();
        OSDisableInterrupts();
        int idle = HasCurrentFrameBuffer() == 0;
        OSEnableInterrupts();
        if (idle && !gDiscErrorGxActive) {
            gDiscErrorGxActive = 1;
            DebugPrint("dr: BEGINNING PRIVATE GX");
            InitVideo(2);
        }
        SetScanlineEffect(0);
        DisplayMessageCentered(sDiscStateMessages[state]);
        OSEnableInterrupts();
    }
    OSDisableInterrupts();
    if (gDiscErrorGxActive && gDiscState == kDiscOk) {
        DebugPrint("dr: ENDING PRIVATE GX");
        gDiscErrorGxActive = 0;
        ShutdownVideo();
    }
    OSEnableInterrupts();
}

// Treats every disc state except OK as active, including a pending reset request.
int IsDiscErrorActive(void) { return gDiscState != kDiscOk; }

// Tests for a reset latched on button release. This state lets mode zero restart even though it counts as an error.
int IsResetRequested(void) { return gDiscState == kDiscResetRequested; }

// Registers the DVD status callback for post-retrace updates and the power button callback with the OS.
void SetupSystemCallbacks(void) {
    VISetPostRetraceCallback(HandleDVDStatus);
    OSSetPowerCallback(ReportPowerButtonPress);
}

// The disc-error reset request: never called in this build (the linker strips its code, while the object keeps its string).
static void QueueReset(void) {
    OSReport("drQueueReset!");
}

// Unregisters the VI post-retrace callback by installing a null pointer.
void ClearPostRetraceCallback(void) {
    VISetPostRetraceCallback((VIRetraceCallback)NULL);
}
