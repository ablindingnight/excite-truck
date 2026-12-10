// Stream banks (0x802E7578-0x802E7770): the global stream-bank manager and its forwarders; this build only
// ever creates the "null" manager. Names are guesses apart from the strings.
// Talks to: spubank.
#include "game/common.h"
#include "game/moduletag.h"
#include <revolution/OS/OS.h>

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
}

void* operator new(size_t size, const char* tag);

class StrmBank {
public:
    virtual ~StrmBank(void) {}
    virtual int LoadBank(s32 a) = 0;
    virtual void UnloadBank(s32 a) = 0;
    virtual void vf14(s32 a, s32 b, s32 c) = 0;
    virtual void vf18(void) = 0;
    virtual void vf1C(void) = 0;
    virtual void vf20(s32 a) = 0;
    virtual int vf24(void) = 0;
    virtual int vf28(void) = 0;
    virtual void vf2C(void) = 0;
    virtual void vf30(void) = 0;
    virtual void vf34(void) = 0;
};

class NullStrmBank : public StrmBank {
public:
    virtual ~NullStrmBank(void);
    virtual int LoadBank(s32 a);
    virtual void UnloadBank(s32 a);
    virtual void vf14(s32 a, s32 b, s32 c);
    virtual void vf18(void);
    virtual void vf1C(void);
    virtual void vf20(s32 a);
    virtual int vf24(void);
    virtual int vf28(void);
    virtual void vf2C(void);
    virtual void vf30(void);
    virtual void vf34(void);
};

StrmBank* gStreamBank;

extern "C" {

StrmBank* CreateNullStreamBank(void);

void InitStreamBanks(void) { gStreamBank = CreateNullStreamBank(); }

void FreeStreamBankManager(void) {
    if (gStreamBank) {
        delete gStreamBank;
        gStreamBank = 0;
    }
}

int LoadStreamBank(s32 a) { return gStreamBank->LoadBank(a); }

void UnloadAudioBank(s32 a) {
    DebugPrint("+StrmUnloadBank");
    gStreamBank->UnloadBank(a);
    DebugPrint("-StrmUnloadBank");
}

void fn_802E765C(s32 a, s32 b, s32 c) { gStreamBank->vf14(a, b, c); }

void fn_802E7684(s32 a) { gStreamBank->vf20(a); }

StrmBank* CreateNullStreamBank(void) {
    OSGetConsoleType();
    DebugPrint("StrmBank: creating 'null' manager");
    return new ("NullStrmBank") NullStrmBank;
}

}  // extern "C"

NullStrmBank::~NullStrmBank(void) {}

int NullStrmBank::LoadBank(s32 a) { return 1; }

void NullStrmBank::UnloadBank(s32 a) {}

void NullStrmBank::vf14(s32 a, s32 b, s32 c) {}

void NullStrmBank::vf18(void) {}

void NullStrmBank::vf1C(void) {}

void NullStrmBank::vf20(s32 a) {}

int NullStrmBank::vf24(void) { return 0; }

int NullStrmBank::vf28(void) { return 0; }

void NullStrmBank::vf2C(void) {}

void NullStrmBank::vf30(void) {}

void NullStrmBank::vf34(void) {}
