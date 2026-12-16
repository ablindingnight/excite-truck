#ifndef GAME_GAMEMODE_H
#define GAME_GAMEMODE_H
// The race mode interface (GameUI) and its common base (GameMode): one per mode (amaster arena, betarace,
// crushmaster, ringchal, zone; aidriver/aiutil/modeinl define a few defaults). __vt__8GameMode lives with amaster.cpp,
// which defines the first out-of-line virtual (Update). The inline members are exactly retail's weak copies (GameUI:
// in overlay/racing; GameMode: in zone, betarace); the others are defined once (amaster, modeinl, aiutil, aidriver).
// Slot signatures take the widest argument list a caller passes (amaster's forwarders pass every register) and
// the overrides' pointer types. One declaration for every unit (port ODR work, 2026-11-16). Names unproven, except FillResults (BetaMaster prints it).
#include "game/common.h"
#include "game/respawn.h"

struct RaceCarRec;
class IDriver;
struct PlayerLook;
struct RaceStandings;
extern "C" int HasGreenFlagStarted(void);

class GameUI {
public:
    virtual ~GameUI(void) {}
    virtual void Update(void);
    virtual void Reset(void);
    virtual void FillStatus(int p);
    virtual void OnGreenFlag(void);
    virtual int CanDriveCar(int car);
    virtual int IsCarActive(int car) const;
    virtual int IsDone(void) const;
    virtual int IsPlayerDriving(int car);
    virtual int IsCarRacing(int car);
    virtual int HasPreRace(void);
    virtual int DrawPreRace(void);
    virtual f32 GetIntroTime(void);
    virtual int DrawIntro(int p);
    virtual void DrawModels(void);
    virtual void DrawEffects(void);
    virtual void DrawGround(void);
    virtual void DrawOverlay(int p) const;
    virtual void DrawReplayOverlay(int p);
    virtual int GetOverlayFlags(int p);
    virtual int ShowsBoostGauge(void) { return 1; }
    virtual int DrawClosure(int p) const { return 0; }
    virtual void DrawPlayerClosure(int view) {}
    virtual int HasClosure(void) { return 0; }
    virtual int CanContinue(void) const { return 1; }
    virtual void DrawPage(void);
    virtual void EnterPage(void);
    virtual void LeavePage(void);
    virtual void UpdatePage(void);
    virtual int HandlePageKey(int p);
    virtual int HasPostRace(void);
    virtual int DrawPostRace(void);
    virtual int DrawTimesPage(void) const;
    virtual int HandleKey(int p, int key);
    virtual void OnCarContact(RaceCarRec* a, RaceCarRec* b, void* p, const f32* hit);
    virtual void OnCarFinish(RaceCarRec* rc, int i);  // Tutorial passes the car index, deity passes the finishing place.
    virtual int Collide(int a, int b);
    virtual void OnCarHitVolume(RaceCarRec* rc, int type, void* other);
    virtual int GetStartPosition(Respawn* out, int idx, int c);
    virtual void OnCarCrash(RaceCarRec* rc);
    virtual void RespawnCarNearPlace(int a, int b);
    virtual void RespawnCar(int car);
    virtual int GetRespawn(int car, Respawn* r, int c);
    virtual void AdjustDamage(int car, PlayerLook* look);
    virtual void FillResults(RaceStandings* r);
    virtual int vfBC(void);
    virtual void LockResults(void);
    virtual void UnlockResults(void);
    virtual void vfC8(void);
    virtual int CanCarBeDamaged(int car);
    virtual int vfD0(void);
    virtual int vfD4(int car);
    virtual int vfD8(void);
    virtual int UsesStuckTimer(void);
    virtual int CheckCarStuck(int car, u8* out);
    virtual int UsesDefaultResults(void);
    virtual void* CreateDeityTaskMgr(void);
    virtual IDriver* CreateDriver(void);  // the mode's AI driver (aidriver.cpp; GameMode's returns 0)
    virtual int vfF0(void);
    virtual void Load(void);
    virtual void LoadOverlays(void) {}
    virtual void UnloadOverlays(void) {}
};

class GameMode : public GameUI {
public:
    GameMode(void);  // inline body: game/gamemodector.h
    virtual ~GameMode(void) {}
    virtual void Update(void);
    virtual void Reset(void);
    virtual void FillStatus(int p) {}
    virtual void OnGreenFlag(void) {}
    virtual int CanDriveCar(int car) { return IsCarActive(car); }
    virtual int IsCarActive(int car) const = 0;
    virtual int IsDone(void) const;
    virtual int IsPlayerDriving(int car);
    virtual int IsCarRacing(int car);
    virtual int HasPreRace(void) { return 0; }
    virtual int DrawPreRace(void) { return 0; }
    virtual f32 GetIntroTime(void);
    virtual int DrawIntro(int p);
    virtual void DrawModels(void) {}
    virtual void DrawEffects(void);
    virtual void DrawGround(void) {}
    virtual void DrawOverlay(int p) const;
    virtual void DrawReplayOverlay(int p);
    virtual int GetOverlayFlags(int p);
    virtual void DrawPage(void) {}
    virtual void EnterPage(void) {}
    virtual void LeavePage(void) {}
    virtual void UpdatePage(void) {}
    virtual int HandlePageKey(int p) { return 0; }
    virtual int HasPostRace(void) { return 0; }
    virtual int DrawPostRace(void) { return 0; }
    virtual int DrawTimesPage(void) const { return 0; }
    virtual int HandleKey(int p, int key);
    virtual void OnCarContact(RaceCarRec* a, RaceCarRec* b, void* p, const f32* hit) {}
    virtual void OnCarFinish(RaceCarRec* rc, int i) {}
    virtual int Collide(int a, int b);
    virtual void OnCarHitVolume(RaceCarRec* rc, int type, void* other) {}
    virtual int GetStartPosition(Respawn* out, int idx, int c) { return 0; }
    virtual void OnCarCrash(RaceCarRec* rc) {}
    virtual void RespawnCarNearPlace(int car_index, int place);
    virtual void RespawnCar(int car);
    virtual int GetRespawn(int car, Respawn* r, int c) { return 0; }
    virtual void AdjustDamage(int car, PlayerLook* look) {}
    virtual void FillResults(RaceStandings* r) = 0;
    virtual int vfBC(void) { return 0; }
    virtual void LockResults(void) {}
    virtual void UnlockResults(void) {}
    virtual void vfC8(void) {}
    virtual int CanCarBeDamaged(int car) { return 1; }
    virtual int vfD0(void) { return 0; }
    virtual int vfD4(int car) {
        int r = 0;
        if (HasGreenFlagStarted() && !IsCarActive(car)) {
            r = 1;
        }
        return r;
    }
    virtual int vfD8(void) { return 0; }
    virtual int UsesStuckTimer(void) { return 1; }
    virtual int CheckCarStuck(int car, u8* out) { return 0; }
    virtual int UsesDefaultResults(void) { return 0; }
    virtual void* CreateDeityTaskMgr(void);
    virtual IDriver* CreateDriver(void);  // the mode's AI driver (aidriver.cpp; GameMode's returns 0)
    virtual int vfF0(void) { return 0; }
    virtual void Load(void) {}

    void FillDefaultResults(RaceStandings* results);
    void* CreateSubTaskMgr(void);
};

extern "C" GameMode* GetGameMode(void);

#endif
