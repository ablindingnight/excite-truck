#ifndef GAME_TUNEDASH_H
#define GAME_TUNEDASH_H
// tunedash.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

enum TuneItemType {
    kTuneSwitch = 0,
    kTuneFloat = 1,
};


extern "C" {
void InitTuneDash(void);
void FreeTuneDash(void);
int DrawTuneDash(void);
int HandleTuneInput(u32 key);
void AddTuneFloat(const char* name, f32* value, f32 min, f32 max, f32 step);
void AddTuneSwitch(const char* name, u8* value);
void EnterTuneDash(void);
}

#endif
