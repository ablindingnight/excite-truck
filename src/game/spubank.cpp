// Sound bank queue (0x801292CC-0x801293A4): loads/unloads the race's .bnk sound bank. Names are guesses.
// SpuQueueLoadBank loads the bank and UnloadAudioBankQueue frees it (both called from raceload).
// fn_80129374, called from gameloop, is a leftover audio call that does nothing on retail because it ends in
// the null stream bank. Talks to: strmbank.
#include "game/common.h"
#include "game/moduletag.h"

extern "C" {
int sprintf(char* buf, const char* fmt, ...);
void DebugPrint(const char* fmt, ...);  // debug print
s32 LoadStreamBank(const char* name);
void UnloadAudioBank(s32 bank);
void fn_802E765C(s32 bank, s32 a, s32 b);
#ifdef __MWERKS__
void fn_802E7684(f32 volume);
#else
/* PORT: MWCC path keeps retail's float argument, see fn_80129374 */
void fn_802E7684(s32 a);  // strmbank.cpp's definition: an int
#endif
}

s32 gSpuBank;

extern "C" {

void* SpuQueueLoadBank(const char* name) {
    char buf[32];
    DebugPrint("SpuQueueLoadBank!");
    sprintf(buf, "%s.bnk", name);
    gSpuBank = LoadStreamBank(buf);
    return (void*)gSpuBank;
}

void UnloadAudioBankQueue(void*) {
    DebugPrint("SpuQueueUnloadBank!");
    UnloadAudioBank(gSpuBank);
    gSpuBank = 0;
}

void fn_80129360(s32 a, s32 b) { fn_802E765C(gSpuBank, a, b); }

void fn_80129374(int mode, int on) {
    f32 v = mode == 1 ? 1.0f : 0.5f;
#ifdef __MWERKS__
    // RETAIL BUG: strmbank's fn_802E7684 takes an int (r3), but retail passes the volume as a float (f1); the callee
    // reads r3, which still holds `mode`. Harmless on PowerPC (separate registers), garbage on x86.
    fn_802E7684(on ? v : 0.0f);
#else
    /* PORT: MWCC path keeps retail's argument registers, see the comment above */
    (void)on;
    (void)v;
    fn_802E7684(mode);  // what the retail callee actually receives
#endif
}

}  // extern "C"
