#ifndef GAME_TUNEDASH_H
#define GAME_TUNEDASH_H
// tunedash.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void AddTuneFloat(const char* name, f32* value, f32 min, f32 max, f32 step);

void AddTuneSwitch(const char* name, u8* value);
int DrawTuneDash(void);
void EnterTuneDash(void);
void FreeTuneDash(void);
int HandleTuneInput(u32 key);
void InitTuneDash(void);

#ifdef __cplusplus
}
#endif

#endif
