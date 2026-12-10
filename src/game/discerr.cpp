// Disc and reset monitor (0x802D98F8-0x802D9C5C): watches the DVD drive state and the reset and
// power buttons from the retrace callback, and shows the disc error screens until the problem is
// gone. Names are guesses apart from the messages.
// drIdle is the background task.
// Talks to: gx, vidsetup, kernel, joy and rjoy, spu, romfont.
#include "game/common.h"
#include "game/moduletag.h"
#include <revolution/GX/GXTypes.h>
#include <revolution/GX/GXFifo.h>
#include <revolution/DVD/dvd.h>
#include <revolution/OS/OSError.h>
#include <revolution/OS/OSInterrupt.h>
#include <revolution/OS/OSStateTM.h>
#include <revolution/VI/vi.h>

extern "C" {
typedef void (*VIRetraceCallback)(u32 count);
typedef void (*OSStateCallback)(void);
void DebugPrint(const char* fmt, ...);  // debug print
void HandleGxFifoOverflow(void);
void ResetSystem(int reason);
void UpdateMenuJoyPads(void);
void UpdateSpuVoices(void);
void UpdateRemoteControllerStatus(void);
int HasCurrentFrameBuffer(void);
void InitVideo(int mode);
void ShutdownVideo(void);
void SetScanlineEffect(int a);
void DisplayMessageCentered(const char* msg);  // shows a message on the ROM-font screen
extern u8 gSpuRefilling;
}

// Screen text for each disc state.
static const char* lbl_8034C80C[] = {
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
// gDiscState: the disc error shown (lbl_8034C80C[state] is its message), mapped from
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

extern "C" {

void ReportPowerButtonPress(void) {
    OSReport((const char*)("POWER BUTTON!\n"));
    gPowerButtonPressed = 1;
}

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
        OSReport((const char*)("DVDError: %d\n"), gDiscState);
    }
    if (GXGetOverflowCount()) {
        HandleGxFifoOverflow();
    }
}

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
            int immediate = (gGxFrameInProgress == 0) ? 1 : 0;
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
        DisplayMessageCentered(lbl_8034C80C[state]);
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

int IsDiscErrorActive(void) { return gDiscState != kDiscOk; }

int IsResetRequested(void) { return gDiscState == kDiscResetRequested; }

void SetupSystemCallbacks(void) {
    VISetPostRetraceCallback((VIRetraceCallback)HandleDVDStatus);
    OSSetPowerCallback((OSStateCallback)ReportPowerButtonPress);
}

// The disc-error reset request: never called in this build (the compiler drops it but keeps its string).
static void QueueReset(void) {  /* Helper name unproven */
    OSReport((const char*)("drQueueReset!"));
}

void ClearPostRetraceCallback(void) {
    VISetPostRetraceCallback((VIRetraceCallback)NULL);
}

}  // extern "C"
