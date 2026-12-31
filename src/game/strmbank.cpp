// Stream banks: the global stream-bank manager and its forwarders; this build only
// ever creates the "null" manager.
// Talks to: spubank.
#include "game/mem.h"
#include "game/common.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <revolution/OS/OS.h>
#include "game/strmbank.h"



class StrmBank {
public:
    // Unused in shipped play. Kernel shutdown would delete the null bank through this empty base destructor.
    virtual ~StrmBank(void) {}
    virtual int LoadBank(const char* name) = 0;
    virtual void UnloadBank(s32 a) = 0;
    virtual void PlaySample(s32 a, s32 b, s32 c) = 0;
    virtual void vf18(void) = 0;
    virtual void vf1C(void) = 0;
    virtual void SetPauseVolume(s32 a) = 0;
    virtual int vf24(void) = 0;
    virtual int vf28(void) = 0;
    virtual void vf2C(void) = 0;
    virtual void vf30(void) = 0;
    virtual void vf34(void) = 0;
};

class NullStrmBank : public StrmBank {
public:
    // Returns 1 as the speech bank handle without opening the requested file.
    virtual int LoadBank(const char* name) { return 1; }
    // Ignores the unload request for the placeholder speech bank.
    virtual void UnloadBank(s32 a) {}
    // Unused in shipped play. The null bank would discard an interlude speech request.
    virtual void PlaySample(s32 a, s32 b, s32 c) {}
    // Unused null bank slot 0x18 takes no arguments and does nothing.
    virtual void vf18(void) {}
    // Unused null bank slot 0x1C leaves bank state unchanged.
    virtual void vf1C(void) {}
    // Ignores both pause volume calls made each game update with the escape menu state.
    virtual void SetPauseVolume(s32 a) {}
    // Unused null bank query at slot 0x24 would return zero.
    virtual int vf24(void) { return 0; }
    // Unused null bank query at slot 0x28 would return zero.
    virtual int vf28(void) { return 0; }
    // Unused null bank slot 0x2C performs no work.
    virtual void vf2C(void) {}
    // Unused null bank slot 0x30 takes no action.
    virtual void vf30(void) {}
    // Unused final null bank slot 0x34 has no effect.
    virtual void vf34(void) {}
};

StrmBank* gStreamBank;

StrmBank* CreateNullStreamBank(void);

// Installs the null stream bank at kernel startup, so bank requests do not load or play samples.
void InitStreamBanks(void) { gStreamBank = CreateNullStreamBank(); }

// Deletes the stream bank if present and clears the global bank pointer.
void FreeStreamBankManager(void) {
    if (gStreamBank) {
        delete gStreamBank;
        gStreamBank = 0;
    }
}

// Passes speech.bnk to the null bank and returns its placeholder handle of 1.
int LoadStreamBank(const char* name) { return gStreamBank->LoadBank(name); }

// Calls the null stream bank's empty unload method. Both DebugPrint calls are silent.
void UnloadAudioBank(s32 bank) {
    DebugPrint("+StrmUnloadBank");
    gStreamBank->UnloadBank(bank);
    DebugPrint("-StrmUnloadBank");
}

// Unused interlude speech wrapper that would forward the bank, sample and zero to the silent player.
void StrmPlayBankSample(s32 a, s32 b, s32 c) { gStreamBank->PlaySample(a, b, c); }

// The Wii caller declares one float with C linkage. This integer parameter receives mode, ignored by the null bank.
extern "C" void StrmSetBankPauseVolume(s32 a) { gStreamBank->SetPauseVolume(a); }

// Discards the console type and always constructs a null stream bank.
StrmBank* CreateNullStreamBank(void) {
    OSGetConsoleType();
    DebugPrint("StrmBank: creating 'null' manager");
    return new ("NullStrmBank") NullStrmBank;
}
