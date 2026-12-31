// Debug keyboard: a small queue of key presses, the last 32 keys for
// matching key sequences, a screenshot hotkey, and the raw input state. The device reads were
// compiled out, leaving only the bookkeeping.
// ReadKey / QueueKey; screenshots go to "shot%02d.tga". Talks to: kernel, gx; joy feeds pad keys into it.
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/keybd.h"
#include "game/kernel.h"
#include "game/homebtn.h"
#include "game/moduletag.h"
#include "game/keycode.h"
#include "game/gx.h"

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

void PollKeyboardInput(void);

// Empty hook after KeyboardInit clears the queue and disables the keyboard channel.
void OnKeyboardInit(void) {}

// Clears the time of the last key and the key queue, and sets the keyboard channel to none (-1).
void KeyboardInit(void) {
    gLastKeyTime = 0;
    ClearKeyQueue();
    gKeyboardChannel[0] = -1;
    OnKeyboardInit();
}

// Unused shutdown reset. The first channel already stays at -1, so keyboard polling skips its input branch.
void ResetKeyboardChannel(void) { gKeyboardChannel[0] = -1; }

// Takes the oldest queued key (0 if none) and returns its code, the low 12 bits; the top 4 bits are the channel (see
// GetLastKeyChannel). F11 or F12 pressed right after Alt takes a screenshot to shot<NN>.tga instead and returns 0.
// Also remembers the last non-zero key returned.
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
    if (key == kKeyF11 || key == kKeyF12) {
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

// Whether a key is waiting in the queue.
int IsKeyWaiting(void) {
    PollKeyboardInput();
    return gKeyQueue[0] != 0;
}

// Empties the key queue.
void ClearKeyQueue(void) { memset(gKeyQueue, 0, sizeof(gKeyQueue)); }

// Always 0.
int ScanCodeToKey(int) { return 0; }

// Ignored while IsHomeButtonActive is true. Otherwise notes the time, appends the key (low 12 bits) to the 32 key
// history, and puts it in the first free slot of the 4 key queue; when the queue is full the oldest key is dropped.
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

// Whether the most recent keys in the history equal the zero-ended list seq, where 0xFFFF in seq matches any key.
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

// The channel (top 4 bits) of the key ReadKey took last, including a read of an empty queue.
int GetLastKeyChannel(void) { return (gLastKeyRead >> 12) & 0xF; }

// Whether the key is marked held.
int IsKeyDown(int key) { return gKeysHeld[key]; }

// Has no effect in this build.
void PollKeyboardInput(void) {
    if (gKeyboardChannel[0] >= 0) {
        u8 report[0x100] = {0};
    }
}

// Copies the stored keyboard state to out and returns 1 when there is one, else returns 0.
int ReadKeyState(JoyStatus* out) {
    if (gKeyStateValid) {
        *out = gKeyState;
        return 1;
    }
    return 0;
}
