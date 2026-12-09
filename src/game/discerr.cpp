// Disc and reset monitor (0x802D98F8-0x802D9C5C): watches the DVD drive state and the reset and
// power buttons from the retrace callback, and shows the disc error screens until the problem is
// gone. Names are guesses apart from the messages.
#include "game/common.h"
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

ModuleTag lbl_8055FE30;
u8 gResetRequested;   // reset pending
volatile u8 lbl_8055FE39;   // reset allowed later
int gDiscState;  // disc state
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
    int wasReset = gDiscState == 1;
    switch (DVDGetDriveStatus()) {
    case 0:
        gDiscState = 0;
        break;
    case -1:
        gDiscState = 2;
        break;
    case 5:
        gDiscState = 4;
        break;
    case 6:
        gDiscState = 5;
        break;
    case 4:
        gDiscState = 3;
        break;
    case 11:
        gDiscState = 6;
        break;
    }
    if (OSGetResetButtonState()) {
        gResetButtonHeld = 1;
    } else if (gResetButtonHeld) {
        gResetButtonHeld = 0;
        gDiscState = 1;
    }
    if (wasReset && gDiscState != 2) {
        gDiscState = 1;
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
    if (gDiscState != 1) {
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
            int immediate = (lbl_8055FE39 == 0) ? 1 : 0;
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
    if (gDiscErrorGxActive && gDiscState == 0) {
        DebugPrint("dr: ENDING PRIVATE GX");
        gDiscErrorGxActive = 0;
        ShutdownVideo();
    }
    OSEnableInterrupts();
}

int IsDiscErrorActive(void) { return gDiscState != 0; }

int IsResetRequested(void) { return gDiscState == 1; }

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
