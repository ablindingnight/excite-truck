#ifndef GAME_JOY_H
#define GAME_JOY_H
// JoyInfo and JoyStatus hold controller state.
// joy.cpp polls the pads, maps buttons to keys and selects the input channel.

#include "game/common.h"
#include "game/math_types.h"

// joy.cpp's pad state (ReadJoyStatus fills one; inputbind.cpp keeps arrays of them, 0x64 apart).

struct JoyInfo {
    // ControlExists checks bit 15 for POV bindings and bits 0 through 7 for axes. Remote input sets it to 0x800F.
    u32 hold;  // offset 0x0
    // Available buttons, independent of presses. Remote updates advertise codes 0-7 and disconnected reads clear it.
    u32 bits;  // offset 0x4
    // Never read or written by name; meaning unknown (s32 between bits and b).
    s32 a;     // offset 0x8
    // Flag bits: only remote updates set any (0x10, then 0x20 with the acceleration); tests for 1, 2 and 8 never pass.
    s32 b;     // offset 0xC
};

// Controller sample kept per channel. Contains the axes, 32 button values,
// direction, acceleration and low-battery flag.
struct JoyStatus {
    // separate members: struct copies use lfs/stfs (an array copies as words)
    f32 x;    // offset 0x0
    // Second axis, -1 to 1: only the Wii Remote sets it, as -4/3 x its tilt angle / pi, clamped.
    f32 y;    // offset 0x4
    // ax2-ax7: sticks B (ax3, ax2), C (ax4, ax5) and D (ax6, ax7) for bindings; no code writes them, so all read 0.
    f32 ax2, ax3, ax4, ax5, ax6, ax7;  // offset 0x8
    // Remote slots 0 through 5 hold 2, 1, B, Minus, A and HOME. Plus goes in slot 7.
    u8 buttons[32];  // offset 0x20
    // Sideways remote directions. Right maps to up, left to down, up to left and down to right.
    u32 dir;         // offset 0x40
    // Pad abilities: remote updates set hold 0x800F, bits 0xFF and b flags 0x10 and 0x20; no code sets b's 1, 2 or 8.
    JoyInfo info;    // offset 0x44
    // Remote acceleration scaled by 0.01 in (-Z, Y, -X) order. The trophy view uses it when info.b has bit 0x20.
    ValVec3 acc;     // offset 0x54
    // Copies the cached low battery warning. An immediate info error of -1 clears the cache. Nothing reads this copy.
    u8 lowBattery;   // offset 0x60
};

// joy.cpp's functions, as it defines them.

void JoyInit(void);
s32* GetJoyButtonMap(void);
int GetButtonState(int chan, int button);
void JoyShutdown(void);
int CountActiveControllers(void);
int ReadJoyStatus(JoyStatus* out, int chan);
int ReadBindingJoyStatus(JoyStatus* out, int chan);
void SetInputChannel(s32 chan);
s32 GetInputChannel(void);
void UpdateMenuJoyPads(void);
void ProcessPlayerInput(void);
int JoyUsesMenuFocus(void);

#endif
