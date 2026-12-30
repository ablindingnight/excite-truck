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
    virtual int LoadBank(const char* name) { return 1; }
    virtual void UnloadBank(s32 a) {}
    virtual void PlaySample(s32 a, s32 b, s32 c) {}
    virtual void vf18(void) {}
    virtual void vf1C(void) {}
    virtual void SetPauseVolume(s32 a) {}
    virtual int vf24(void) { return 0; }
    virtual int vf28(void) { return 0; }
    virtual void vf2C(void) {}
    virtual void vf30(void) {}
    virtual void vf34(void) {}
};

StrmBank* gStreamBank;

StrmBank* CreateNullStreamBank(void);

void InitStreamBanks(void) { gStreamBank = CreateNullStreamBank(); }

// Deletes the stream bank if present and clears the global bank pointer.
void FreeStreamBankManager(void) {
    if (gStreamBank) {
        delete gStreamBank;
        gStreamBank = 0;
    }
}

int LoadStreamBank(const char* name) { return gStreamBank->LoadBank(name); }

// Passes the bank ID to the current stream bank's unload method between two DebugPrint calls.
void UnloadAudioBank(s32 bank) {
    DebugPrint("+StrmUnloadBank");
    gStreamBank->UnloadBank(bank);
    DebugPrint("-StrmUnloadBank");
}

void StrmPlayBankSample(s32 a, s32 b, s32 c) { gStreamBank->PlaySample(a, b, c); }

// C name: spubank.cpp calls it with a float and it takes an int, which links only under C: the original was C here.
extern "C" void StrmSetBankPauseVolume(s32 a) { gStreamBank->SetPauseVolume(a); }

// Discards the console type and always constructs a null stream bank.
StrmBank* CreateNullStreamBank(void) {
    OSGetConsoleType();
    DebugPrint("StrmBank: creating 'null' manager");
    return new ("NullStrmBank") NullStrmBank;
}
