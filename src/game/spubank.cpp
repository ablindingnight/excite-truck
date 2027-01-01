// Handles requests for recorded speech during races. These requests never load or play a voice clip.
// Race setup asks for speech.bnk. The game keeps two copies of a stand-in number, one for race setup
// and one for the speech player. Regular race sounds load separately.
// When the track closes, the game clears both copies. There is no speech bank to free.
// Runs but does nothing: each pass through the race loop makes two speech volume requests.
// The pause menu determines the requested levels, but neither request changes the sound.
// Unused: a scripted scene would need a speech cue to request a voice clip. No shipped scene contains a speech cue.
// Talks to: raceload, strmbank, gameloop, interlude.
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

// Add .bnk to the name and ask the speech player to load the bank.
// Keep the stand-in number the speech player returns and give race setup a copy.
s32 SpuQueueLoadBank(const char* name) {
    char buf[32];
    DebugPrint("SpuQueueLoadBank!");
    sprintf(buf, "%s.bnk", name);
    gSpuBank = LoadStreamBank(buf);
    return gSpuBank;
}

// Ask the speech player to unload the bank using the number kept here, then clear that number.
// Ignore the copy passed back by race setup. Race setup clears its own copy separately.
void UnloadAudioBankQueue(s32) {
    DebugPrint("SpuQueueUnloadBank!");
    UnloadAudioBank(gSpuBank);
    gSpuBank = 0;
}

// Unused: a speech cue in a scripted scene would send the bank number, the voice clip number
// and a third value fixed at zero to the speech player. Nothing would play.
void SpuPlayBankSpeech(s32 a, s32 b) { StrmPlayBankSample(gSpuBank, a, b); }

// Runs but does nothing: with the pause menu closed, the game requests half volume and then full volume.
// With the menu open the game requests silence twice. On Wii the speech player receives the numbers
// identifying the two requests instead of the intended volumes and ignores both.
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
