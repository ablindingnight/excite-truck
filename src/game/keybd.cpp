// Wii Remote buttons and directions feed menus, races and replays. Players cannot use a keyboard here.
// The game keeps up to four inputs in order, each with its controller number. A fifth displaces the oldest.
// The queue rejects new inputs while the HOME Menu is open. Clearing the queue leaves a separate history of
// the last 32 accepted inputs, which keeps no controller numbers.
// Unused: a demo title screen would check for Up, Down, Left, Right as the last four inputs and set
// the menu music volume to zero on a match. The US game starts without the option that selects that screen.
// The regular title screen never checks the sequence.
// Keyboard polling supplies no presses or held keys. No Wii Remote input maps to the screenshot shortcut.
// Talks to: rjoy, joy, homebtn, widgetwin, gameloop, replay, popwarn, kernel, gx.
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

// Take the oldest queued input. Return its key code from the low 12 bits, or zero for an empty queue.
// Keep the high four bits for the controller number and remember the last nonzero key returned.
// Unused: with Alt as the last nonzero key returned, F11 or F12 would request a numbered screenshot and return zero.
// The game would divide the picture into tiles. For a new request, F11 would select no tile and capture would stop
// on the next frame copy. F12 would select the first tile, but the game has nowhere to save the numbered file.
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
