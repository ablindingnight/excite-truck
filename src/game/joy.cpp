// Joystick input (0x80129400-0x80129BD4): polls the four pads as the "JoyUpdate" background task and
// turns button presses and stick directions into key events through two key maps, with key repeat.
// Names are guesses.
// Talks to: rjoy (Wii Remote), keybd (key queue), bg.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/joy.h"
#include "game/joydir.h"
#include "game/keycode.h"

struct JoyPad {
    u32 lastTime;       // offset 0x0
    s32 repeat;         // offset 0x4
    u8 changed;         // offset 0x8
    u8 prev[14];        // offset 0x9
    u32 prevDir;        // offset 0x18
    JoyStatus status;   // offset 0x1C
};

struct KeyMap {
    u8 enabled;     // offset 0x0
    u8 stickDirs;   // offset 0x1
    u8 ownerOnly;   // offset 0x2
    u16 keys[14];   // offset 0x4
};

extern "C" {
void* memset(void* p, int c, size_t n);
void UpdateRemoteControllerStatus(void);
void GetRemoteStatus(JoyStatus* status, int chan);
int GetControllerConnectionStatus(int chan);
void QueueKey(int key);
u32 GetMilliseconds(void);
void InitializeWiiControllers(void);
void ShutdownWpadControllers(void);
void InitJoyButtonMap(s32* map);
void RegisterBackgroundTask(void (*fn)(void), const char* name);
void RemoveBackgroundFunction(void (*fn)(void));
}

JoyPad gJoyPads[4];
KeyMap gGameKeyMap;  // game keys
KeyMap gMenuKeyMap;  // menu keys
s32 gJoyButtonMap[14];  // key slot -> button index
u8 gStickArrowsEnabled;      // stick arrows enabled
s32 gInputChannel;     // owning pad (-1: any)

extern "C" {

void JoyUpdate(void) {
    UpdateRemoteControllerStatus();
    for (int i = 0; i < 4; i++) {
        GetRemoteStatus(&gJoyPads[i].status, i);
    }
}

void InitKeyMaps(void) {
    gGameKeyMap.enabled = 1;
    gMenuKeyMap.enabled = 1;
    gGameKeyMap.ownerOnly = 0;
    gGameKeyMap.keys[1] = 'X';
    gGameKeyMap.keys[0] = 'T';
    gGameKeyMap.keys[4] = kKeyEscape;
    gGameKeyMap.keys[2] = 'C';
    gGameKeyMap.keys[3] = 'S';
    gMenuKeyMap.ownerOnly = 1;
    gMenuKeyMap.stickDirs = 0;
    gMenuKeyMap.keys[1] = kKeyEnter;
    gMenuKeyMap.keys[4] = kKeyPause;
    gMenuKeyMap.keys[0] = ' ';
    gMenuKeyMap.keys[2] = 'o';
    gMenuKeyMap.keys[3] = kKeyEscape;
    gMenuKeyMap.keys[12] = kKeyPageUp;
    gMenuKeyMap.keys[5] = 0;
    gMenuKeyMap.keys[7] = 0;
    gMenuKeyMap.keys[6] = 0;
    gMenuKeyMap.keys[8] = 0;
}

void QueueJoyKey(int key, int chan) { QueueKey(key | (chan & 0xF) << 12); }

void ProcessJoyPadInput(JoyPad* p, int chan, KeyMap* m) {
    int key = 0;
    if (m->enabled) {
        u32 dir = p->status.dir;
        if (dir == 0 && m->stickDirs && gStickArrowsEnabled) {
            if (p->status.x < -0.5f) {
                dir |= kJoyLeft;
            } else if (p->status.x > 0.5f) {
                dir |= kJoyRight;
            }
            if (p->status.y < -0.5f) {
                dir |= kJoyUp;
            } else if (p->status.y > 0.5f) {
                dir |= kJoyDown;
            }
        }
        switch (dir & (dir ^ p->prevDir)) {
        case kJoyUp:
            key = kKeyUp;
            break;
        case kJoyDown:
            key = kKeyDown;
            break;
        case kJoyLeft:
            key = kKeyLeft;
            break;
        case kJoyRight:
            key = kKeyRight;
            break;
        }
        p->prevDir = dir;
        if (dir) {
            p->changed = 1;
        }
    }
    if (key) {
        QueueJoyKey(key, chan);
    }
}

void UpdateJoyRepeat(JoyPad* p) {
    u32 now = GetMilliseconds();
    if (p->changed) {
        s32 delay = p->repeat ? 125 : 250;
        if ((s32)(now - p->lastTime) > delay) {
            p->lastTime = now;
            p->prevDir = 0;
            p->repeat++;
        }
    } else {
        p->lastTime = now;
        p->repeat = 0;
    }
}

void UpdateJoyPad(JoyPad* p, int chan, KeyMap* m) {
    int active = 0;
    u16 key;
    if (!m->ownerOnly || gInputChannel == -1 || gInputChannel == chan) {
        active = 1;
    }
    p->changed = 0;
    if (active) {
        ProcessJoyPadInput(p, chan, m);
    }
    const s32* mapping = gJoyButtonMap;
    for (int i = 0; i < 14; ++mapping, ++i) {
        s32 idx = *mapping;
        if (idx >= 0 && (key = m->keys[i]) != 0 && active) {
            const u8 b = p->status.buttons[idx];
            if (b) {
                p->changed = 1;
                if (!p->prev[i]) {
                    QueueJoyKey(key, chan);
                }
            }
            p->prev[i] = b;
        }
    }
    UpdateJoyRepeat(p);
}

void JoyInit(void) {
    InitializeWiiControllers();
    RegisterBackgroundTask(JoyUpdate, "JoyUpdate");
    InitKeyMaps();
    gStickArrowsEnabled = 1;
    memset(gJoyButtonMap, -1, sizeof(gJoyButtonMap));
    InitJoyButtonMap(gJoyButtonMap);
}

s32* GetJoyButtonMap(void) { return gJoyButtonMap; }

int ReadJoyStatus(JoyStatus* out, int chan);

int GetButtonState(int chan, int button) {
    JoyStatus s;
    if (ReadJoyStatus(&s, chan) && gJoyButtonMap[button] >= 0) {
        return s.buttons[gJoyButtonMap[button]];
    }
    return 0;
}

void JoyShutdown(void) {
    RemoveBackgroundFunction(JoyUpdate);
    ShutdownWpadControllers();
}

int CountActiveControllers(void) {
    int n = 0;
    for (int i = 0; i < 4; i++) {
        if (GetControllerConnectionStatus(i)) {
            n++;
        }
    }
    return n;
}

int ReadJoyStatus(JoyStatus* out, int chan) {
    int ok = GetControllerConnectionStatus(chan);
    if (ok) {
        *out = gJoyPads[chan].status;
    } else {
        memset(out, 0, sizeof(JoyStatus));
    }
    return ok;
}

int fn_80129AE8(JoyStatus* out, int chan) { return ReadJoyStatus(out, chan); }

void SetInputChannel(s32 chan) { gInputChannel = chan; }

s32 GetInputChannel(void) { return gInputChannel; }

void UpdateMenuJoyPads(void) {
    for (int i = 0; i < 4; i++) {
        UpdateJoyPad(&gJoyPads[i], i, &gMenuKeyMap);
    }
}

void ProcessPlayerInput(void) {
    for (int i = 0; i < 4; i++) {
        UpdateJoyPad(&gJoyPads[i], i, &gGameKeyMap);
    }
}

int fn_80129BC4(void) { return 1; }

}  // extern "C"
