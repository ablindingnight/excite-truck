#ifndef GAME_GAMEMODE_H
#define GAME_GAMEMODE_H
// The base of the race modes: one class per mode (amaster arena, betarace, crushmaster, ringchal, zone;
// aiutil/modeinl define a few defaults). __vt__8GameMode lives with amaster.cpp, which defines the first
// out-of-line virtual (Update). The inline members have copies in overlay, racing, zone and betarace; the others
// are defined once (amaster, modeinl, aiutil).
// Slot signatures take the widest argument list a caller passes and the overrides' pointer types.
// FillResults is the game's name (BetaMaster prints it).
#include "game/amaster.h"
#include "game/common.h"
#include "game/respawn.h"

class CarBody;
class IDriver;
struct PlayerLook;
struct RaceStandings;

// What a race mode decides for the AI (0x2C vtable, all pure): where a car drives to, whether its lap counts, what a
// contact means and where it starts again. deity.cpp asks it.
class ISubTaskMgr {
public:
    virtual ~ISubTaskMgr(void) = 0;
    virtual int GetDriveTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags) = 0;
    virtual int GetGridTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags) = 0;
    virtual int CanCountLaps(int car, s32 ai) = 0;
    virtual void OnCarContact(int a, int b, const RVec3* point, const RVec3* vector) = 0;
    virtual int vf1C(int x) = 0;
    virtual void Update(void) = 0;
    virtual void Reset(void) = 0;
    virtual int GetRespawn(CarPlace* out, int car, s32 ai, int mode) = 0;
};

// Supplies the empty body that runs when a derived task manager reaches its pure virtual base destructor.
inline ISubTaskMgr::~ISubTaskMgr(void) {}

// The default task manager allows laps and supplies no drive, grid or respawn target. Race modes can override it.
class CSubTaskMgr : public ISubTaskMgr {
public:
    // Ends the default manager's lifetime without calling Reset or touching any task state.
    virtual ~CSubTaskMgr(void) {}
    virtual int GetDriveTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags);
    virtual int GetGridTarget(V2* pos, f32* speed, int car, s32* ai, u32* flags);
    virtual int CanCountLaps(int car, s32 ai);
    virtual void OnCarContact(int a, int b, const RVec3* point, const RVec3* vector);
    virtual int vf1C(int x);
    virtual void Update(void);
    virtual void Reset(void);
    virtual int GetRespawn(CarPlace* out, int car, s32 ai, int mode);
};

// Interface for the current arena or race controller in gCurrentArenaMaster.
// Covers car activity, contacts, overlays, completion and results.
class GameMode {
public:
    GameMode(void);  // inline body: game/gamemodector.h
    // Leaves shutdown of the tutorial and clearing the current master pointer to ShutdownArenaMaster.
    virtual ~GameMode(void) {}
    virtual void Update(void);
    // Unused: all five masters override this empty reset.
    virtual void Reset(void) {}
    // Adds no mode data to the state packet, preserving the deity and damage fields already filled in.
    virtual void FillStatus(StatePacket* p) {}
    // Takes no further action after StartGreenFlag sets the race flag.
    virtual void OnGreenFlag(void) {}
    // Uses the mode's car activity test as its driving permission check.
    virtual int CanDriveCar(int car) { return IsCarActive(car); }
    virtual int IsCarActive(int car) const = 0;
    virtual int IsDone(void) const;
    virtual int IsPlayerDriving(int car);
    virtual int IsCarRacing(int car);
    // Declines the pre-race overlay, so setup leaves the preRace pointer null in every mode.
    virtual int HasPreRace(void) { return 0; }
    // Draws nothing on the unused pre-race path. Zero would set only the overlay's unread finish flag.
    virtual int DrawPreRace(void) { return 0; }
    virtual f32 GetIntroTime(void);
    virtual int DrawIntro(int p);
    // Adds no mode models between the fence and tutorial draws in the effects pass.
    virtual void DrawModels(void) {}
    virtual void DrawEffects(void);
    // Adds no mode markings after the start and finish line pass.
    virtual void DrawGround(void) {}
    virtual void DrawOverlay(int p) const {}
    virtual void DrawReplayOverlay(int p);
    virtual int GetOverlayFlags(int p) { return 0; }
    virtual int ShowsBoostGauge(void) { return 1; }
    virtual int DrawClosure(int p) const { return 0; }
    virtual void DrawPlayerClosure(int view) {}
    virtual int HasClosure(void) { return 0; }
    virtual int CanContinue(void) const { return 1; }
    virtual void DrawPage(void) {}
    virtual void EnterPage(void) {}
    virtual void LeavePage(void) {}
    virtual void UpdatePage(void) {}
    virtual int HandlePageKey(int p) { return 0; }
    virtual int HasPostRace(void) { return 0; }
    virtual int DrawPostRace(void) { return 0; }
    virtual int DrawTimesPage(void) const { return 0; }
    virtual int HandleKey(int p, int key) { return 0; }
    virtual void OnCarContact(CarBody* a, CarBody* b, const ValVec3* p, const ValVec3* hit) {}
    virtual void OnCarFinish(CarBody* rc, int i) {}
    virtual void Collide(int a, int b);
    virtual void OnCarHitVolume(CarBody* rc, int type, void* other) {}
    virtual int GetStartPosition(Respawn* out, int idx, int c) { return 0; }
    virtual void OnCarCrash(CarBody* rc) {}
    virtual void RespawnCarNearPlace(int car_index, int place);
    virtual void RespawnCar(int car);
    virtual int GetRespawn(int car, Respawn* r, int c) { return 0; }
    virtual void AdjustDamage(int car, PlayerLook* look) {}
    virtual void FillResults(RaceStandings* r) = 0;
    virtual int vfBC(void) { return 0; }
    virtual void LockResults(void) {}
    virtual void UnlockResults(void) {}
    virtual void PreStepCars(void) {}
    virtual int CanCarBeDamaged(int car) { return 1; }
    virtual int vfD0(void) { return 0; }
    // Unused default. Tests whether the green flag has started and the given car is inactive.
    virtual int vfD4(int car) {
        return HasGreenFlagStarted() && !IsCarActive(car);
    }
    virtual int vfD8(void) { return 0; }
    virtual int UsesStuckTimer(void) { return 1; }
    virtual int CheckCarStuck(int car, u8* out) { return 0; }
    virtual int UsesDefaultResults(void) { return 0; }
    virtual CSubTaskMgr* CreateDeityTaskMgr(void);
    virtual IDriver* CreateDriver(void) { return 0; }  // the mode's AI driver
    virtual int vfF0(void) { return 0; }
    virtual void Load(void) {}
    virtual void LoadOverlays(void) {}
    virtual void UnloadOverlays(void) {}

    void FillDefaultResults(RaceStandings* results);
    CSubTaskMgr* CreateSubTaskMgr(void);
};

GameMode* GetGameMode(void);
CSubTaskMgr* CreateChallengeSubTaskMgr(void);

#endif
