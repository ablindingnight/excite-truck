// Debug keyboard (0x802E46AC-0x802E4C14): a small queue of key presses, the last 32 keys for
// matching key sequences, a screenshot hotkey, and the raw input state. The device reads were
// compiled out, leaving only the bookkeeping. Names are guesses apart from the file name pattern.
// ReadKey / QueueKey; screenshots go to "shot%02d.tga". Talks to: kernel, gx; joy feeds pad keys into it.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/keycode.h"

extern "C" {
void* memset(void* dst, int c, size_t n);
int sprintf(char* buf, const char* fmt, ...);
s32 GetMilliseconds(void);                         // milliseconds
int IsHomeButtonActive(void);                         // keys locked
void TakeScreenshot(const char* name, int full);  // save screenshot
}

// The raw input state.
struct KeyState {
    KeyState(void) {}
    f32 x0, y0, x1, y1, x2, y2, x3, y3;  // offset 0x0
    u8 keys[0x20];   // offset 0x20
    s32 w40;         // offset 0x40
    s32 w44[6];      // offset 0x44
    s32 w5C;         // offset 0x5C
    u8 valid;        // offset 0x60
};

u16 gKeyQueue[4];   // queued keys
u8 gKeyStateValid;
u16 gLastKeyRead;      // last key read
s32 gLastKeyTime;      // time of the last key
u16 gPreviousKey;      // previous key
s32 gScreenshotNumber;      // screenshot number
s32 gKeyboardChannel[2] = {-1, 0};  // device channel
KeyState gKeyState;
u16 gKeyHistory[0x20];  // key history
u8 gKeysHeld[0x100];  // keys held

extern "C" {

void ClearKeyQueue(void);
void fn_802E4A2C(void);

void fn_802E46AC(void) {}

void KeyboardInit(void) {
    gLastKeyTime = 0;
    ClearKeyQueue();
    gKeyboardChannel[0] = -1;
    fn_802E46AC();
}

void ResetKeyboardChannel(void) { gKeyboardChannel[0] = -1; }

int ReadKey(void) {
    fn_802E4A2C();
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
    fn_802E4A2C();
    return gKeyQueue[0] != 0;
}

void ClearKeyQueue(void) { memset(gKeyQueue, 0, sizeof(gKeyQueue)); }

int ScanCodeToKey(int) { return 0; }

void QueueKey(u16 key) {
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

void fn_802E4A2C(void) {
    if (gKeyboardChannel[0] >= 0) {
        u8 report[0x100] = {0};
    }
}

int ReadKeyState(KeyState* out) {
    if (gKeyStateValid) {
        *out = gKeyState;
        return 1;
    }
    return 0;
}

}  // extern "C"
