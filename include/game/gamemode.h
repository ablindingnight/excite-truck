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
    // Unused empty draw hook. All five masters override it, including the null master with its own empty draw.
    virtual void DrawOverlay(int p) const {}
    virtual void DrawReplayOverlay(int p);
    // Requests no overlay flags for any player. All five masters override this default.
    virtual int GetOverlayFlags(int p) { return 0; }
    // Allows the racing overlay to request the boost gauge when the camera racer slot is active.
    virtual int ShowsBoostGauge(void) { return 1; }
    // Unused default that draws nothing and returns zero. Every master with a closure overrides this method.
    virtual int DrawClosure(int p) const { return 0; }
    // Adds nothing for the individual view after the closure timer finishes.
    virtual void DrawPlayerClosure(int view) {}
    // Unused default returning false. Only arena overlays ask at draw time, and all four arena masters return true.
    virtual int HasClosure(void) { return 0; }
    // Unused default. DrawContinue checks HasClosure first and every master with a closure overrides CanContinue.
    virtual int CanContinue(void) const { return 1; }
    // Draws nothing for the arena page. The screen mode table lists it, but no selector enters mode 15.
    virtual void DrawPage(void) {}
    // Does no setup on entry to the unused arena page.
    virtual void EnterPage(void) {}
    // Releases nothing when leaving the dormant arena page.
    virtual void LeavePage(void) {}
    // Advances no state on the unused arena page's update tick.
    virtual void UpdatePage(void) {}
    // Leaves every key unhandled on the dormant arena page.
    virtual int HandlePageKey(int p) { return 0; }
    // Keeps setup from allocating a post-race overlay in any mode.
    virtual int HasPostRace(void) { return 0; }
    // Draws nothing and would end the post-race overlay on its first draw. Setup never creates it.
    virtual int DrawPostRace(void) { return 0; }
    // Leaves the times page to the results overlay's DrawTimes fallback.
    virtual int DrawTimesPage(void) const { return 0; }
    // Returns unhandled for any player key that gets past the tutorial handler.
    virtual int HandleKey(int p, int key) { return 0; }
    // Ignores both cars and the contact vectors. Collision awards have a separate Collide hook.
    virtual void OnCarContact(CarBody* a, CarBody* b, const ValVec3* p, const ValVec3* hit) {}
    // Ignores finish notifications. The race director passes the finishing place and the tutorial passes a car index.
    virtual void OnCarFinish(CarBody* rc, int i) {}
    virtual void Collide(int a, int b);
    // Ignores the surface code and shape passed for a car hitting a volume.
    virtual void OnCarHitVolume(CarBody* rc, int type, void* other) {}
    // Leaves the start slot unset and returns zero so InitCarStart can choose its usual placement.
    virtual int GetStartPosition(Respawn* out, int idx, int c) { return 0; }
    // Changes nothing before CrashCar sends the tutorial event and initializes the crash state.
    virtual void OnCarCrash(CarBody* rc) {}
    virtual void RespawnCarNearPlace(int car_index, int place);
    virtual void RespawnCar(int car);
    // Supplies no respawn point, letting the race director try the AI manager and then a line position.
    virtual int GetRespawn(int car, Respawn* r, int c) { return 0; }
    // Leaves the car's damage tweak unchanged before event scaling and the career adjustment.
    virtual void AdjustDamage(int car, PlayerLook* look) {}
    virtual void FillResults(RaceStandings* r) = 0;
    // Returns zero in the unused slot between filling and locking results.
    virtual int vfBC(void) { return 0; }
    // Takes no mode-specific lock after the record manager locks race results.
    virtual void LockResults(void) {}
    // Does nothing when the record manager releases the race results lock.
    virtual void UnlockResults(void) {}
    // Makes no changes between the interlude AI orders and the car step's mass list lookup.
    virtual void PreStepCars(void) {}
    // Allows damage for any car that passes the earlier checks in CanBeDamaged.
    virtual int CanCarBeDamaged(int car) { return 1; }
    // Returns zero in the unused slot before the green flag and car activity test.
    virtual int vfD0(void) { return 0; }
    // Unused default. Tests whether the green flag has started and the given car is inactive.
    virtual int vfD4(int car) {
        return HasGreenFlagStarted() && !IsCarActive(car);
    }
    // Returns zero in the unused slot immediately before UsesStuckTimer.
    virtual int vfD8(void) { return 0; }
    // Enables the race director's UpdateStuck call for this mode. 1 in every mode (BetaMaster's override is 1 too).
    virtual int UsesStuckTimer(void) { return 1; }
    // Leaves the stuck byte alone and asks the hybrid driver to check distance travelled instead.
    virtual int CheckCarStuck(int car, u8* out) { return 0; }
    // Makes FillArenaResults return success so the record manager skips its fallback deity snapshot.
    virtual int UsesDefaultResults(void) { return 0; }
    virtual CSubTaskMgr* CreateDeityTaskMgr(void);
    // Returns no driver, so both car builders fall back to their event type checks.
    virtual IDriver* CreateDriver(void) { return 0; }  // the mode's AI driver
    // Returns zero from an unused slot between driver creation and loading the mode.
    virtual int vfF0(void) { return 0; }
    // Loads no mode resources when the physics task calls LoadArenaMaster.
    virtual void Load(void) {}
    // Adds no mode overlays between common overlay setup and the race overlay reset.
    virtual void LoadOverlays(void) {}
    // Frees no mode resources before ShutdownRaceOverlays shuts down the shared overlays.
    virtual void UnloadOverlays(void) {}

    void FillDefaultResults(RaceStandings* results);
    CSubTaskMgr* CreateSubTaskMgr(void);
};

GameMode* GetGameMode(void);
CSubTaskMgr* CreateChallengeSubTaskMgr(void);

#endif
