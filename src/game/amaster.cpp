// Arena masters: the current event's game mode ("master"), created by
// event type, and the global functions that forward to it; a few GameMode helpers; and the null
// master used when the event has none.
// InitializeArenaMaster creates it by event type (ZoneMaster, BetaMaster, ring challenge, crush) or a
// NullArenaMaster; the forwarders include HandleCarRespawn, ApplyDamageFactor and DrawArenaTimesPage.
// Talks to: zone, betarace, ringchal, crushmaster, tutorial, deity, awards.
#include "game/raceopts.h"
#include "game/amaster.h"
#include "game/gameloop.h"
#include "game/mem.h"
#include "game/playerlook.h"
#include "game/raceresultentry.h"
#include "game/common.h"
#include "game/ringchal.h"
#include "game/driver.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/gamemode.h"
#include "game/gamemodector.h"
#include "game/racesetup.h"
#include "game/gamedb.h"
#include "game/eventtype.h"
#include "game/deity.h"
#include "game/tutorial.h"
#include "game/awards.h"
#include "game/pathcareer.h"
#include "game/subtask.h"
#include "game/zone.h"

// The master for events without one of their own.
class NullArenaMaster : public GameMode {
public:
    virtual ~NullArenaMaster(void) {}
    virtual int UsesDefaultResults(void) { return 1; }
    virtual void Reset(void) {}
    virtual void Update(void) {}
    virtual int IsCarActive(int car) const { return 1; }
    virtual int IsDone(void) const { return 0; }
    virtual void DrawOverlay(int p) const {}
    virtual void FillResults(RaceStandings* r) {}
    virtual void LockResults(void) {}
    virtual void UnlockResults(void) {}
    virtual void Collide(int, int) {}
    virtual f32 GetIntroTime(void) { return 4.0f; }
    virtual int GetOverlayFlags(int p) { return (GetNumPlayers() > 1) ? 0x160B : 0x564B; }
    virtual int vf100(void) { return 1; }
    virtual int IsPlayerDriving(int car) { return 1; }
    virtual int IsCarRacing(int car) { return 1; }
    virtual int vfD4(int car) { return 0; }
};

GameMode* CreateBetaMaster(const RaceSetup* s);
GameMode* CreateCrushMaster(const RaceSetup* s);

GameMode* gCurrentArenaMaster;     // current master
u8 gGreenFlagStarted;            // race started
u32 gArenaEventType;           // event type
f32 gTimeSinceArenaDone;           // time since the master finished
f32 damageFactor = 1.0f;    // damage factor
f32 gCarRumbleLevels[kRaceCarSlots];

// Makes the master for the event type (ZoneMaster, RingChalMaster, BetaMaster or CrushMaster, by the event type);
// other types are a fatal error.
GameMode* CreateArenaMaster(const RaceSetup* setup) {
    switch (setup->opts.type) {
    case kEventZone:
        return CreateZoneMaster(setup);
    case kEventFreestyle:
        return CreateRingChalMaster(setup);
    case kEventExcite:
        return CreateBetaMaster(setup);
    case kEventCrush:
        return CreateCrushMaster(setup);
    default:
        GamePanic("Can't create master for arena event 0x%x", setup->opts.type);
        return NULL;
    }
}

// Makes the master (a real one only when the type has bit 0x200, else the null master), reads the event's
// damage_factor, starts the tutorial and clears the green-flag flag and done timer.
void InitializeArenaMaster(const RaceSetup* setup) {
    u32 type = setup->opts.type;
    gArenaEventType = type;
    if (type & 0x200) {
        gCurrentArenaMaster = CreateArenaMaster(setup);
    } else {
        gCurrentArenaMaster = new ("null_amaster") NullArenaMaster;
    }
    damageFactor = GetEvent(setup->opts.event)->node->GetFloat("damage_factor", 1.0f);
    gGreenFlagStarted = 0;
    InitTutorial();
    gTimeSinceArenaDone = 0.0f;
}

void LoadArenaMaster(void) { gCurrentArenaMaster->Load(); }

// WorldEndCommon shuts down tutorial challenges, deletes and clears
// gCurrentArenaMaster, and zeroes gCarRumbleLevels for all car slots.
void ShutdownArenaMaster(void) {
    ShutdownTutorialChallenges();
    delete gCurrentArenaMaster;
    gCurrentArenaMaster = NULL;
    for (int i = 0; i < kRaceCarSlots; i++) {
        gCarRumbleLevels[i] = 0.0f;
    }
}

GameMode* GetGameMode(void) { return gCurrentArenaMaster; }

// Resets the master, green flag and car rumble levels. It starts the
// tutorial challenge and clears the time since the arena ended.
void ResetMasterState(void) {
    gCurrentArenaMaster->Reset();
    gGreenFlagStarted = 0;
    for (int i = 0; i < kRaceCarSlots; i++) {
        gCarRumbleLevels[i] = 0.0f;
    }
    StartTutorialChallenge();
    gTimeSinceArenaDone = 0.0f;
}

// Steps the master and the tutorial; while the master is done it adds one step (0.0167 s) per call to the time since
// it was done, else zeroes it.
void UpdateArenaMaster(void) {
    gCurrentArenaMaster->Update();
    UpdateTutorial();
    if (gCurrentArenaMaster->IsDone()) {
        gTimeSinceArenaDone += kFrameTime;
    } else {
        gTimeSinceArenaDone = 0.0f;
    }
}

void GameMode::Update(void) {}

void FillArenaStatus(StatePacket* p) { gCurrentArenaMaster->FillStatus(p); }

void DrawArenaOverlay(int player) { gCurrentArenaMaster->DrawOverlay(player); }

void DrawArenaReplayOverlay(int player) { gCurrentArenaMaster->DrawReplayOverlay(player); }

int GetArenaOverlayFlags(int player) { return gCurrentArenaMaster->GetOverlayFlags(player); }

// Sets gGreenFlagStarted, then calls the arena master's OnGreenFlag. All modes inherit the empty handler.
void StartGreenFlag(void) {
    gGreenFlagStarted = 1;
    gCurrentArenaMaster->OnGreenFlag();
}

int HasGreenFlagStarted(void) { return gGreenFlagStarted; }

// False once the tutorial is done; otherwise the master decides.
int IsPlayerDrivingCar(int car) {
    if (IsTutorialDone()) {
        return 0;
    }
    return gCurrentArenaMaster->IsPlayerDriving(car);
}

int IsCarRacing(int car) { return gCurrentArenaMaster->IsCarRacing(car) && !IsTutorialTaskLeaving(); }

int IsArenaDone(void) { return gCurrentArenaMaster->IsDone(); }

// Forwards both cars, the contact position and the hit vector to the current arena master's contact handler.
void HandleCarContact(CarBody* car, CarBody* other_car, const ValVec3* contact, const ValVec3* hit) {
    gCurrentArenaMaster->OnCarContact(car, other_car, contact, hit);
}

void NotifyCarsCollided(int a, int b) { gCurrentArenaMaster->Collide(a, b); }

// A tutorial task gets the first say about where a car respawns; otherwise the master does.
int HandleCarRespawn(Respawn* out, int car, int mode) {
    if (QueryTutorialTask(out, car, mode)) {
        return 1;
    }
    return gCurrentArenaMaster->GetStartPosition(out, car, mode);
}

void RespawnArenaCar(int car) { gCurrentArenaMaster->RespawnCar(car); }

// The master adjusts the damage first, then it is scaled by the event's damage_factor and the career's adjustment.
void ApplyDamageFactor(int car, PlayerLook* look) {
    gCurrentArenaMaster->AdjustDamage(car, look);
    look->damage_tweak *= damageFactor;
    CareerAdjustDamage(car, look);
}

// Has the master fill the results; returns 1 when the master does not use the default results.
int FillArenaResults(RaceStandings* results) {
    gCurrentArenaMaster->FillResults(results);
    return gCurrentArenaMaster->UsesDefaultResults() == 0;
}

void LockArenaResults(void) { gCurrentArenaMaster->LockResults(); }

void UnlockArenaResults(void) { gCurrentArenaMaster->UnlockResults(); }

// Returns 1 if the tutorial handles the key. Otherwise returns the current arena master's result.
int HandleMasterKey(int p, u16 key) {
    if (HandleTutorialKey(p, key)) {
        return 1;
    }
    return gCurrentArenaMaster->HandleKey(p, key);
}

int DrawArenaPostRace(void) { return gCurrentArenaMaster->DrawPostRace(); }

void DrawArenaModels(void) { gCurrentArenaMaster->DrawModels(); }

void DrawArenaEffects(void) { gCurrentArenaMaster->DrawEffects(); }

int DrawArenaPreRace(void) { return gCurrentArenaMaster->DrawPreRace(); }

int DrawArenaIntro(int player) { return gCurrentArenaMaster->DrawIntro(player); }

// ResultsOverlay::Draw gets the master's result unless a tutorial is active.
// Drawing the tutorial returns one to skip the usual times page.
int DrawArenaTimesPage(void) {
    if (IsTutorialTaskActive()) {
        DrawTutorial();
        return 1;
    }
    return gCurrentArenaMaster->DrawTimesPage();
}

// ResetDeity uses the tutorial intro time during a tutorial and the master's
// intro time otherwise.
f32 GetArenaIntroTime(void) {
    if (IsTutorialTaskActive()) {
        return GetTutorialIntroTime();
    } else {
        return gCurrentArenaMaster->GetIntroTime();
    }
}

int HasArenaPostRace(void) { return gCurrentArenaMaster->HasPostRace(); }

int HasArenaPreRace(void) { return gCurrentArenaMaster->HasPreRace(); }

int GetMasterRespawn(int car, Respawn* out, int mode) { return gCurrentArenaMaster->GetRespawn(car, out, mode); }

f32 GetCarRumbleLevel(int i) { return gCarRumbleLevels[i]; }

void SetCarRumbleLevel(int car_index, f32 rumble) { gCarRumbleLevels[car_index] = rumble; }

void DrawArenaPage(void) { gCurrentArenaMaster->DrawPage(); }

void EnterArenaPage(void) { gCurrentArenaMaster->EnterPage(); }

// Mode 15 is never selected. Leaving its arena page would run an empty event hook.
void LeaveArenaPage(void) { gCurrentArenaMaster->LeavePage(); }

// The game loop never ticks the mode 15 page. No event supplies a page update.
void UpdateArenaPage(void) { gCurrentArenaMaster->UpdatePage(); }

// The unused arena page would pass every key through to normal input handling.
int HandleArenaPageKey(int p) { return gCurrentArenaMaster->HandlePageKey(p); }

// True once the master has been done for more than 4 seconds.
int HasArenaFinishDelayElapsed(void) { return gTimeSinceArenaDone > 4.0f; }

// Requires more than four seconds of consecutive updates reporting the event complete.
int IsArenaOver(void) { return gTimeSinceArenaDone > 4.0f; }

// Passes the two car indices and code 2 to the collision award hook, which records nothing.
void GameMode::Collide(int a, int b) { AwardsCarCollision(a, b, 2); }

// Returns CanDriveCar after the green flag starts, or zero while the flag is clear.
int GameMode::IsPlayerDriving(int car) {
    if (gGreenFlagStarted) {
        return CanDriveCar(car);
    }
    return 0;
}

// Returns IsCarActive after the green flag starts, or zero while the flag is clear.
int GameMode::IsCarRacing(int car) {
    if (gGreenFlagStarted) {
        return IsCarActive(car);
    }
    return 0;
}

// Starts track recovery. Zone first resets gate, combo and streak state for an active human only.
void GameMode::RespawnCar(int car) { TeleportCarToTrack(car); }

// Unused base recovery. Every event overrides it, even Excite which calls the same place-based teleport.
void GameMode::RespawnCarNearPlace(int car_index, int place) { TeleportCarNearPlace(car_index, place); }

// Seeds Excite standings with the current places and zero scores before the event copies in each car's total.
void GameMode::FillDefaultResults(RaceStandings* results) { InitializeDeitySnapshot(results); }

// Excite without a challenge child gets the default manager, which always allows laps to count.
CSubTaskMgr* GameMode::CreateSubTaskMgr(void) { return CreateSubTaskManager(0); }
