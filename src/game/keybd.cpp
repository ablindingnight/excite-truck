// Debug keyboard (0x802E46AC-0x802E4C14): a small queue of key presses, the last 32 keys for
// matching key sequences, a screenshot hotkey, and the raw input state. The device reads were
// compiled out, leaving only the bookkeeping. Names are guesses apart from the file name pattern.
// ReadKey / QueueKey; screenshots go to "shot%02d.tga". Talks to: kernel, gx; joy feeds pad keys into it.
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/keybd.h"
#include "game/kernel.h"
#include "game/homebtn.h"
#include "game/moduletag.h"
#include "game/keycode.h"

extern "C" {
void TakeScreenshot(const char* name, int full);  // save screenshot
}

u16 gKeyQueue[4];   // queued keys
u8 gKeyStateValid;
u16 gLastKeyRead;      // last key read
s32 gLastKeyTime;      // time of the last key
u16 gPreviousKey;      // previous key
s32 gScreenshotNumber;      // screenshot number
s32 gKeyboardChannel[2] = {-1, 0};  // device channel
JoyStatus gKeyState;
u16 gKeyHistory[0x20];  // key history
u8 gKeysHeld[0x100];  // keys held

extern "C" {

void PollKeyboardInput(void);

void fn_802E46AC(void) {}

void KeyboardInit(void) {
    gLastKeyTime = 0;
    ClearKeyQueue();
    gKeyboardChannel[0] = -1;
    fn_802E46AC();
}

void ResetKeyboardChannel(void) { gKeyboardChannel[0] = -1; }

int ReadKey(void) {
    PollKeyboardInput();
    u16 k = gKeyQueue[0];
    gLastKeyRead = k;
    u32 code = k & ~0xF000;
    if (code) {
        for (int i = 0; i < 3; i++) {
            gKeyQueue[i] = gKeyQueue[i + 1];
        }
        gKeyQueue[3] = 0;
    }
    u16 key = code;
    // Written with &&: an || folds into a range check; retail has two compares.
    if (!(key != kKeyF11 && key != kKeyF12)) {
        if (gPreviousKey == kKeyAlt) {
            char name[0x20];
            sprintf(name, "shot%02d.tga", gScreenshotNumber);
            TakeScreenshot(name, key == kKeyF12);
            gScreenshotNumber++;
            key = 0;
        }
    }
    if (key) {
        gPreviousKey = key;
    }
    return key;
}

int IsKeyWaiting(void) {
    PollKeyboardInput();
    return gKeyQueue[0] != 0;
}

void ClearKeyQueue(void) { memset(gKeyQueue, 0, sizeof(gKeyQueue)); }

int ScanCodeToKey(int) { return 0; }

void QueueKey(int key) {
    if (IsHomeButtonActive()) {
        return;
    }
    gLastKeyTime = GetMilliseconds();
    for (int i = 0; i < 0x1F; i++) {
        gKeyHistory[i] = gKeyHistory[i + 1];
    }
    gKeyHistory[0x1F] = key & 0xFFF;
    for (int i = 0; i < 4; i++) {
        if (gKeyQueue[i] == 0) {
            gKeyQueue[i] = key;
            return;
        }
    }
    for (int i = 0; i < 3; i++) {
        gKeyQueue[i] = gKeyQueue[i + 1];
    }
    gKeyQueue[3] = key;
}

int MatchKeySequence(const u16* seq) {
    const u16* p = seq;
    int n = 0;
    while (*p != 0) {
        n++;
        p++;
    }
    p = &gKeyHistory[0x20 - n];
    for (int i = 0; i < n; i++, seq++, p++) {
        u16 c = *seq;
        if (*p != c && c != 0xFFFF) {
            return 0;
        }
    }
    return 1;
}

u32 GetLastKeyChannel(void) { return (gLastKeyRead >> 12) & 0xF; }

int IsKeyDown(int key) { return gKeysHeld[key]; }

void PollKeyboardInput(void) {
    if (gKeyboardChannel[0] >= 0) {
        u8 report[0x100] = {0};
    }
}

int ReadKeyState(JoyStatus* out) {
    if (gKeyStateValid) {
        *out = gKeyState;
        return 1;
    }
    return 0;
}

}  // extern "C"
