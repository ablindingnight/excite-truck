// Sub-task manager stub (0x8013C9F4-0x8013CB10): factory for the default ("csubtasktmgr") manager,
// whose virtual methods all do nothing. Names are guesses apart from the allocation tag.
// Main function: CreateSubTaskManager (CSubTaskMgr). Race modes such as crushmaster, tutorial, zone and
// betarace supply their own manager instead.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/red2.h"

void* operator new(size_t size, const char* tag);

class CSubTaskMgr {
public:
    virtual ~CSubTaskMgr(void);
    virtual int GetDriveTarget(void);
    virtual int vf10(void);
    virtual int vf14(void);
    virtual void vf18(void);
    virtual int vf1C(void);
    virtual void Update(void);
    virtual void Reset(void);
    virtual int GetRespawn(void);
};



extern "C" {

CSubTaskMgr* CreateSubTaskManager(int type) {
    if (type == 0) {
        return new ("csubtasktmgr") CSubTaskMgr;
    }
#ifndef __MWERKS__
    // PORT: retail falls off the end with r3 = type (a non-null garbage pointer). Both callers pass 0, so the PC
    // returns NULL here instead of reproducing it.
    return 0;
#endif
}

void fn_8013CA3C(int, int) {}

}  // extern "C"

CSubTaskMgr::~CSubTaskMgr(void) {}
int CSubTaskMgr::GetDriveTarget(void) { return 0; }
int CSubTaskMgr::vf14(void) { return 1; }
int CSubTaskMgr::vf1C(void) { return 0; }
int CSubTaskMgr::vf10(void) { return 0; }
void CSubTaskMgr::vf18(void) {}
void CSubTaskMgr::Update(void) {}
void CSubTaskMgr::Reset(void) {}
int CSubTaskMgr::GetRespawn(void) { return 0; }
