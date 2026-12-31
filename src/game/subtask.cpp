// Sub-task manager stub: factory for the default ("csubtasktmgr") manager, which allows lap counting and gives no
// drive, grid or respawn target. Main function: CreateSubTaskManager (CSubTaskMgr). Beta races get it when the event
// has no challenge child; crushmaster and zone supply their own. Called by: amaster, carrival (the empty SetCarRival),
// deity.
#include "game/mem.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/red2.h"
#include "game/respawn.h"
#include "game/subtask.h"

// The same class as in game/gamemode.h, but with its destructor defined here.
// It also has no ISubTaskMgr base: with the base, this file would get that class's destructor and data too.
class CSubTaskMgr {
public:
    virtual ~CSubTaskMgr(void);
    virtual int GetDriveTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags);
    virtual int GetGridTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags);
    virtual int CanCountLaps(int car, s32 ai);
    virtual void OnCarContact(int a, int b, const RVec3* point, const RVec3* vector);
    virtual int vf1C(int x);
    virtual void Update(void);
    virtual void Reset(void);
    virtual int GetRespawn(CarPlace* out, int car, s32 ai, int mode);
};



// Returns a new CSubTaskMgr when type is 0 (the value both callers pass).
CSubTaskMgr* CreateSubTaskManager(int type) {
    if (type == 0) {
        return new ("csubtasktmgr") CSubTaskMgr;
    }
#ifndef __MWERKS__
    // PORT: the game falls off the end and returns `type` (a non-null garbage pointer). Both callers pass 0, so the PC
    // returns NULL here instead of reproducing it.
    return 0;
#endif
}

// Unused. Rival assignment stays disabled and its private car list stays empty. Would ignore both indices.
void SetCarRival(int, int) {}

// Needs no manager-specific cleanup when the default race task manager is deleted.
CSubTaskMgr::~CSubTaskMgr(void) {}
// Returns zero and leaves all outputs alone. DeityCar clears the flags before calling and ignores the result.
int CSubTaskMgr::GetDriveTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags) { return 0; }
// Allows lap counting for every car and AI state. The caller still checks the unlimited laps setting.
int CSubTaskMgr::CanCountLaps(int car, s32 ai) { return 1; }
// Unused subtask slot. The default manager ignores the argument and returns zero.
int CSubTaskMgr::vf1C(int x) { return 0; }
// Leaves the AI's grid target and speed unchanged. The grid driver ignores the zero return value.
int CSubTaskMgr::GetGridTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags) { return 0; }
// Ignores car contacts passed to the default subtask manager.
void CSubTaskMgr::OnCarContact(int a, int b, const RVec3* point, const RVec3* vector) {}
// Does nothing when the lap crossing pass updates the default subtask manager.
void CSubTaskMgr::Update(void) {}
// Leaves the default manager unchanged when the race resets after the physics objects.
void CSubTaskMgr::Reset(void) {}
// Declines to supply a respawn position, so the caller chooses a spot on the player's safe line or the AI's race line.
int CSubTaskMgr::GetRespawn(CarPlace* out, int car, s32 ai, int mode) { return 0; }
