#ifndef GAME_JOY_H
#define GAME_JOY_H

#include "game/common.h"

// joy.cpp's pad state (ReadJoyStatus fills one; inputbind.cpp keeps arrays of them, 0x64 apart). Names are guesses.

struct JoyInfo {
    u32 hold;  // offset 0x0
    u32 bits;  // offset 0x4
    s32 a;     // offset 0x8
    s32 b;     // offset 0xC
};

struct JoyStatus {
    // separate members: struct copies use lfs/stfs (an array copies as words)
    f32 x;    // offset 0x0
    f32 y;    // offset 0x4
    f32 ax2, ax3, ax4, ax5, ax6, ax7;  // offset 0x8
    u8 buttons[32];  // offset 0x20
    u32 dir;         // offset 0x40
    JoyInfo info;    // offset 0x44
    f32 acc[3];      // offset 0x54
    u8 lowBattery;   // offset 0x60
};

// joy.cpp's functions, as it defines them.
#ifdef __cplusplus
extern "C" {
#endif

int ReadJoyStatus(JoyStatus* out, int chan);
void SetInputChannel(s32 chan);
void UpdateMenuJoyPads(void);

int GetButtonState(int chan, int button);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
s32* GetJoyButtonMap(void);
int JoyUsesMenuFocus(void);
int CountActiveControllers(void);
s32 GetInputChannel(void);
void JoyInit(void);
void JoyShutdown(void);
void ProcessPlayerInput(void);
int ReadBindingJoyStatus(JoyStatus* out, int chan);
#ifdef __cplusplus
}
#endif

#endif
