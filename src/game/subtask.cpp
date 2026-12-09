// Sub-task manager stub (0x8013C9F4-0x8013CAD8): factory for the default ("csubtasktmgr") manager,
// whose virtual methods all do nothing. Names are guesses apart from the allocation tag.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/menu.h"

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


extern const u32 lbl_8055E198 = ARGB(0xFF, 0xFF, 0, 0);
static MenuItem lbl_8042FB10;
u32 lbl_8055E19C = ARGB(0x7F, 0, 0, 0);
extern const u32 lbl_8055E1A0 = ARGB(0xFF, 0xFF, 0, 0);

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
