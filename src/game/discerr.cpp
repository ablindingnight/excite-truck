// Disc errors and system buttons share one background task across menus and races. After each video
// retrace HandleDVDStatus checks the drive and polls the reset event. The first false poll after a true
// one requests a reset. A separate OS callback records a power press.
// The drIdle background task waits out audio refills. It asks ResetSystem for a restart or power down.
// A reset seen during a graphics frame waits for the next call outside an audio refill. If a fatal drive error
// has replaced the reset state by then, the restart goes to the Wii Menu. No registered callback vetoes it.
// For drive errors drIdle loops, updating controllers and sound and showing the built-in message with the
// ROM font. A pending reset counts as a disc error to other systems but has its own branch here.
// Unused: QueueReset (stripped) and private video setup and teardown. The frame buffer outlives the task.
// Talks to: gx, kernel, bg, joy, rjoy, spu, romfont, homebtn.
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

// Post-retrace drive check. OSGetResetButtonState consumes a latched event. A true poll followed by a false
// one sets reset even over a fatal drive error. Otherwise only a fatal error displaces a pending reset.
// Also check for graphics command buffer overflow.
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

// gx.cpp registers "drIdle". Return during an audio refill. Otherwise check deferred reset and power first.
// Leave the loop when the drive is OK. A pending reset requests a restart now or defers it during a graphics
// frame. Fatal errors, absent or wrong discs, an open cover and read errors show messages instead.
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

// A pending reset lets ResetSystem restart even though IsDiscErrorActive counts that state as an error.
int IsResetRequested(void) { return gDiscState == kDiscResetRequested; }

// Registers the DVD status callback for post-retrace updates and the power button callback with the OS.
void SetupSystemCallbacks(void) {
    VISetPostRetraceCallback(HandleDVDStatus);
    OSSetPowerCallback(ReportPowerButtonPress);
}

// Unused: the linker stripped this report and kept its string. It would not queue a reset.
static void QueueReset(void) {
    OSReport("drQueueReset!");
}

// Unregisters the VI post-retrace callback by installing a null pointer.
void ClearPostRetraceCallback(void) {
    VISetPostRetraceCallback((VIRetraceCallback)NULL);
}
