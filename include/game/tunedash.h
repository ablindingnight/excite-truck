#ifndef GAME_TUNEDASH_H
#define GAME_TUNEDASH_H
// World setup and teardown and the tuning list are live. Unused: mode 19's draw, input and enter hooks.
#include "game/common.h"

enum TuneItemType {
    kTuneSwitch = 0,
    kTuneFloat = 1,
};


void InitTuneDash(void);
void FreeTuneDash(void);
int DrawTuneDash(void);
int HandleTuneInput(u32 key);
void AddTuneFloat(const char* name, f32* value, f32 min, f32 max, f32 step);
void AddTuneSwitch(const char* name, u8* value);
void EnterTuneDash(void);

#endif
