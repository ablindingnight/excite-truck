// Supplies the default rules for lap counting, computer driving and returning trucks to the track.
// Excite Race, Versus and Ring Challenge let the game count laps and leave the computer driver's
// target position and speed unchanged both on the starting grid and while driving.
// Gate Challenge leaves those targets unchanged too, but permits lap counting only while the truck's
// lap number is below ten. Tutorial permits lap counting and can supply a starting speed.
// Crush Challenge sets the computer driver's target position and speed and prevents lap counting.
// If the event gives no return spot, the game starts with the player's position along the course
// or a computer opponent's position on the racing line. Near the finish line the game can move the
// starting point back for a player's truck, even when the computer steers. From the chosen starting
// point the game searches forward past blocked spots.
// Unused: assigning a rival would have no effect on either truck.
// Talks to: deity, amaster, betarace, tutorial, zone, crushmaster, ringchal, carrival.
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

// Unused: the game never enables rivalries or fills the list of possible rivals.
// The rival assignment would ignore both truck numbers.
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
// The default rules give no return spot. The game then searches along the course for the player's truck
// or along the racing line for a computer opponent.
int CSubTaskMgr::GetRespawn(CarPlace* out, int car, s32 ai, int mode) { return 0; }
