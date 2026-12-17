// Sound bank queue (0x801292CC-0x801293A4): loads/unloads the race's .bnk sound bank. Names are guesses.
// SpuQueueLoadBank loads the bank and UnloadAudioBankQueue frees it (both called from raceload).
// SpuSetBankPauseVolume, called from gameloop, is a leftover audio call that does nothing because it ends in
// the null stream bank. Talks to: strmbank.
#include <stdio.h>
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"

extern "C" {
int LoadStreamBank(const char* name);
void UnloadAudioBank(s32 bank);
void StrmPlayBankSample(s32 a, s32 b, s32 c);
#ifdef __MWERKS__
void StrmSetBankPauseVolume(f32 volume);
#else
// PORT: the Wii path keeps the game's float argument, see SpuSetBankPauseVolume
void StrmSetBankPauseVolume(s32 a);  // strmbank.cpp's definition: an int
#endif
}

s32 gSpuBank;

extern "C" {

s32 SpuQueueLoadBank(const char* name) {
    char buf[32];
    DebugPrint("SpuQueueLoadBank!");
    sprintf(buf, "%s.bnk", name);
    gSpuBank = LoadStreamBank(buf);
    return gSpuBank;
}

void UnloadAudioBankQueue(s32) {
    DebugPrint("SpuQueueUnloadBank!");
    UnloadAudioBank(gSpuBank);
    gSpuBank = 0;
}

void SpuPlayBankSpeech(s32 a, s32 b) { StrmPlayBankSample(gSpuBank, a, b); }

void SpuSetBankPauseVolume(int mode, int on) {
    f32 v = mode == 1 ? 1.0f : 0.5f;
#ifdef __MWERKS__
    // BUG in the game: strmbank's StrmSetBankPauseVolume takes an int, but the volume is passed as a float, so it gets whatever
    // `mode` left behind. Harmless on the Wii, garbage on x86.
    StrmSetBankPauseVolume(on ? v : 0.0f);
#else
    // PORT: the Wii path keeps the game's arguments, see the comment above
    (void)on;
    (void)v;
    StrmSetBankPauseVolume(mode);  // what the callee actually receives
#endif
}

}  // extern "C"
