// Wii Remote input. The JoyUpdate background task copies four samples. ReadJoyStatus returns a connected
// remote's sample or zeros. Driving bindings read those samples separately from the key queue.
// 1. Menus take keys from the selected channel (-1 allows all). Minus, 2, B, 1, Plus and A give Space, Enter,
//    o, Escape, Pause and PageUp. Replay uses this map and also reads channel 0 for camera directions.
// 2. Excite Race, Challenge, Versus and Tutorial accept game keys from any channel. The first five buttons
//    above give T, X, C, S and Escape. Both maps share held states across map changes and race restarts.
// 3. The game checks one remote at a time in channel order. On each remote it queues a single new D-pad
//    direction before new button presses. Two new directions on the same remote at once give no arrow.
//    Holding a direction or mapped button keeps the repeat timer going. Only arrows repeat.
//    While HOME is open the game discards new keys.
// Unused: stick arrows. Neither map enables them.
// Talks to: rjoy, bg, keybd, widgetwin, gameloop, replay, inputbind.
#include "game/bg.h"

struct JoyStatus;
#include "game/keybd.h"
#include <string.h>
#include "game/common.h"
#include "game/rjoy.h"
#include "game/kernel.h"
#include "game/moduletag.h"
#include "game/joy.h"
#include "game/joydir.h"
#include "game/keycode.h"

struct JoyPad {
    // GetMilliseconds() of the last repeat, or of the last frame with nothing held.
    u32 lastTime;       // offset 0x0
    // Repeats of the held input: the first comes after 250 ms, later ones after 125.
    s32 repeat;         // offset 0x4
    // 1 when a direction or mapped button is down this frame: it means held, not changed.
    u8 changed;         // offset 0x8
    // Each key slot's button state last frame, to find new presses.
    u8 prev[14];        // offset 0x9
    // Last frame's direction bits; cleared to make a held arrow repeat.
    u32 prevDir;        // offset 0x18
    // This remote's latest status, copied by the JoyUpdate background task.
    JoyStatus status;   // offset 0x1C
};

struct KeyMap {
    // Always 1 (InitKeyMaps). It gates only the arrow keys, not the button keys.
    u8 enabled;     // offset 0x0
    // Always 0, so the stick never makes arrow keys.
    u8 stickDirs;   // offset 0x1
    // 1 (menu map): only pad gInputChannel queues keys, or any pad when that is -1. Game map: 0.
    u8 ownerOnly;   // offset 0x2
    // Key code per slot (0 none), queued when button gJoyButtonMap[slot] goes down.
    u16 keys[14];   // offset 0x4
};


JoyPad gJoyPads[4];
KeyMap gGameKeyMap;  // game keys
KeyMap gMenuKeyMap;  // menu keys
s32 gJoyButtonMap[14];  // key slot -> button index
u8 gStickArrowsEnabled;      // stick arrows enabled
s32 gInputChannel;     // owning pad (-1: any)

// Requests a Wii Remote update, then copies status for all four channels, including disconnected remotes.
// The game reuses the previous readings only when the clock has advanced by 1 to 14 milliseconds since the last
// poll. If the clock still shows the last poll time, the game takes a fresh reading.
void JoyUpdate(void) {
    UpdateRemoteControllerStatus();
    for (int i = 0; i < 4; i++) {
        GetRemoteStatus(&gJoyPads[i].status, i);
    }
}

// Enables both key maps: the game map, for any pad, gets 'T', 'X', 'C', 'S' and Escape; the menu map, owner-only,
// Space, Enter, 'o', Escape, Pause and PageUp.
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

// Queues a pad key after ORing the low four bits of its channel into the high nibble of the 16-bit key.
void QueueJoyKey(int key, int chan) { QueueKey(key | (chan & 0xF) << 12); }

// Queue an arrow for exactly one new direction bit. Holding one direction and adding another counts.
// Two new bits together give no arrow. Unused: the stick fallback (see top).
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

// After more than 250 ms since idle, then more than 125 ms per repeat, clear the direction history for the
// next poll. A held mapped button also keeps this timer running. Button history is separate.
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

// Queues one pad's key events through the map, unless it is owner-only and gInputChannel is another pad: arrows, then
// each mapped button's key as it goes down; then UpdateJoyRepeat.
void UpdateJoyPad(JoyPad* p, int chan, KeyMap* m) {
    u16 key;
    int active = !m->ownerOnly || gInputChannel == -1 || gInputChannel == chan;
    p->changed = 0;
    if (active) {
        ProcessJoyPadInput(p, chan, m);
    }
    for (int i = 0; i < 14; ++i) {
        s32 idx = gJoyButtonMap[i];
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

// Starts the controllers, registers JoyUpdate and sets up both key maps. The global stick arrow switch
// is on, but neither map enables stick directions.
void JoyInit(void) {
    InitializeWiiControllers();
    RegisterBackgroundTask(JoyUpdate, "JoyUpdate");
    InitKeyMaps();
    gStickArrowsEnabled = 1;
    memset(gJoyButtonMap, -1, sizeof(gJoyButtonMap));
    InitJoyButtonMap(gJoyButtonMap);
}

// Returns the shared 14-entry map from key slots to pad button indices. Unmapped slots start at -1.
s32* GetJoyButtonMap(void) { return gJoyButtonMap; }


// ConfirmGarageCar gets the mapped button state, or zero for a failed read or unmapped button.
int GetButtonState(int chan, int button) {
    JoyStatus s;
    if (ReadJoyStatus(&s, chan) && gJoyButtonMap[button] >= 0) {
        return s.buttons[gJoyButtonMap[button]];
    }
    return 0;
}

// Unused: the front-end loop never returns to ShutdownSystems. Would remove JoyUpdate and stop WPAD.
void JoyShutdown(void) {
    RemoveBackgroundFunction(JoyUpdate);
    ShutdownWpadControllers();
}

// The controls menu uses the number of connected channels as the
// limit for its rumble shutdown loop.
int CountActiveControllers(void) {
    int n = 0;
    for (int i = 0; i < 4; i++) {
        if (GetControllerConnectionStatus(i)) {
            n++;
        }
    }
    return n;
}

// Button and camera checks get the saved pad state on a connected
// channel. A disconnected channel returns zero and clears the output.
int ReadJoyStatus(JoyStatus* out, int chan) {
    int ok = GetControllerConnectionStatus(chan);
    if (ok) {
        *out = gJoyPads[chan].status;
    } else {
        memset(out, 0, sizeof(JoyStatus));
    }
    return ok;
}

// Reads the saved pad state for a binding and returns connection status. A disconnected pad clears the output.
int ReadBindingJoyStatus(JoyStatus* out, int chan) { return ReadJoyStatus(out, chan); }

// Sets the pad for owner-only key maps and wireless checks. A channel of -1 permits any pad.
void SetInputChannel(s32 chan) { gInputChannel = chan; }

// Returns the number of the one Wii Remote the menus listen to, or -1 for any. During name entry the wireless
// warning checks only that Wii Remote.
// Unused: with -1, the warning would check all four.
s32 GetInputChannel(void) { return gInputChannel; }

// Updates all four pads with the menu map, accepting new key presses only from the owner when one is set.
void UpdateMenuJoyPads(void) {
    for (int i = 0; i < 4; i++) {
        UpdateJoyPad(&gJoyPads[i], i, &gMenuKeyMap);
    }
}

// Updates all four pads with the game key map, which accepts input from every channel.
void ProcessPlayerInput(void) {
    for (int i = 0; i < 4; i++) {
        UpdateJoyPad(&gJoyPads[i], i, &gGameKeyMap);
    }
}

// Always reports menu focus support. The button factory still chooses IButton for param0 equal to 1.
int JoyUsesMenuFocus(void) { return 1; }
