// Sound bank queue: loads/unloads the race's .bnk sound bank.
// SpuQueueLoadBank loads the bank and UnloadAudioBankQueue frees it (both called from raceload).
// SpuSetBankPauseVolume, called from gameloop, is a leftover audio call that does nothing because it ends in
// the null stream bank. Talks to: strmbank.
#include <stdio.h>
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/spubank.h"
#include "game/strmbank.h"

// C linkage keeps the same symbol despite different argument types in the two Wii translation units.
extern "C" {
#ifdef __MWERKS__
void StrmSetBankPauseVolume(f32 volume);
#else
// PORT: the Wii path keeps the game's float argument, see SpuSetBankPauseVolume
void StrmSetBankPauseVolume(s32 a);  // strmbank.cpp's definition: an int
#endif
}

s32 gSpuBank;

// Appends .bnk to the name and saves and returns LoadStreamBank's result. NullStrmBank just returns 1.
s32 SpuQueueLoadBank(const char* name) {
    char buf[32];
    DebugPrint("SpuQueueLoadBank!");
    sprintf(buf, "%s.bnk", name);
    gSpuBank = LoadStreamBank(buf);
    return gSpuBank;
}

// Ignores the argument and clears gSpuBank. The null stream bank's unload method does nothing.
void UnloadAudioBankQueue(s32) {
    DebugPrint("SpuQueueUnloadBank!");
    UnloadAudioBank(gSpuBank);
    gSpuBank = 0;
}

// Unused interlude speech path. Passes the bank, sample and zero to a stream player that does nothing.
void SpuPlayBankSpeech(s32 a, s32 b) { StrmPlayBankSample(gSpuBank, a, b); }

// SetBankVolumesForPause calls this for modes 0 and 1.
// The null stream bank ignores both calls.
void SpuSetBankPauseVolume(int mode, int on) {
    f32 v = mode == 1 ? 1.0f : 0.5f;
#ifdef __MWERKS__
    // BUG in the game: the volume goes out in f1, but the int callee reads r3, still `mode`, and hands that to the
    // null bank, which ignores it. The host passes mode explicitly.
    StrmSetBankPauseVolume(on ? v : 0.0f);
#else
    // PORT: the Wii path keeps the game's arguments, see the comment above
    (void)on;
    (void)v;
    StrmSetBankPauseVolume(mode);  // what the callee actually receives
#endif
}
