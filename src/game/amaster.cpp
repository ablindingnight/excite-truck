// Arena masters (0x801B81E0-0x801B8B84): the current event's game mode ("master"), created by
// event type, and the global functions that forward to it; a few GameMode helpers; and the null
// master used when the event has none. Names are guesses apart from the messages and keys.
// InitializeArenaMaster creates it by event type (ZoneMaster, BetaMaster, ring challenge, crush) or a
// NullArenaMaster; the forwarders include HandleCarRespawn, ApplyDamageFactor and DrawArenaTimesPage.
// Talks to: zone, betarace, ringchal, crushmaster, tutorial, deity, awards.
#include "game/playerlook.h"
#include "game/raceresultentry.h"
#include "game/common.h"
#include "game/driver.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/gamemode.h"
#include "game/gamemodector.h"
#include "game/racesetup.h"
#include "game/gamedb.h"
#include "game/eventtype.h"

class CSubTaskMgr;  // existing factory implementation type in subtask.cpp

extern "C" {
void InitTutorial(void);
void ShutdownTutorialChallenges(void);
void StartTutorialChallenge(void);
void UpdateTutorial(void);
int DrawTutorial(void);
f32 GetTutorialTime(void);
int HandleTutorialKey(int a, int b);
int GetTutorialTaskState(void);
int IsTutorialDone(int car);
int QueryTutorialTask(int a, int b, int c);
int IsTutorialTaskActive(void);
void CareerAdjustDamage(int car, PlayerLook* look);
int AwardsCarCollision(int a, int b, int c);
void TeleportCarToTrack(int car_index);
void TeleportCarNearPlace(int car_index, int b);
int InitializeDeitySnapshot(RaceStandings* snapshot);
CSubTaskMgr* CreateSubTaskManager(int a);
}


void* operator new(size_t size, const char* tag);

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
    virtual int Collide(int a, int b) {
#ifndef __MWERKS__
        // PORT: retail's body is a bare blr, so the (unused) result is r3 = this; give the PC the same value.
        return (int)(size_t)this;
#endif
    }
    virtual f32 GetIntroTime(void) { return 4.0f; }
    virtual int GetOverlayFlags(int p) { return (GetNumPlayers() > 1) ? 0x160B : 0x564B; }
    virtual int vf100(void) { return 1; }
    virtual int IsPlayerDriving(int car) { return 1; }
    virtual int IsCarRacing(int car) { return 1; }
    virtual int vfD4(int car) { return 0; }
};

extern "C" {
GameMode* CreateZoneMaster(const RaceSetup* s);
GameMode* CreateRingChalMaster(const RaceSetup* s);
GameMode* CreateBetaMaster(const RaceSetup* s);
GameMode* CreateCrushMaster(const RaceSetup* s);
}

GameMode* gCurrentArenaMaster;     // current master
u8 gGreenFlagStarted;            // race started
u32 gArenaEventType;           // event type
f32 gTimeSinceArenaDone;           // time since the master finished
f32 damageFactor = 1.0f;    // damage factor
f32 gCarRumbleLevels[8];

extern "C" {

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

void ShutdownArenaMaster(void) {
    ShutdownTutorialChallenges();
    delete gCurrentArenaMaster;
    gCurrentArenaMaster = NULL;
    for (int i = 0; i < 8; i++) {
        gCarRumbleLevels[i] = 0.0f;
    }
}

GameMode* GetGameMode(void) { return gCurrentArenaMaster; }

void ResetMasterState(void) {
    gCurrentArenaMaster->Reset();
    gGreenFlagStarted = 0;
    for (int i = 0; i < 8; i++) {
        gCarRumbleLevels[i] = 0.0f;
    }
    StartTutorialChallenge();
    gTimeSinceArenaDone = 0.0f;
}

void GameMode::Reset(void) {}

void UpdateArenaMaster(void) {
    gCurrentArenaMaster->Update();
    UpdateTutorial();
    if (gCurrentArenaMaster->IsDone()) {
        gTimeSinceArenaDone += 0.016683351f;
    } else {
        gTimeSinceArenaDone = 0.0f;
    }
}

void GameMode::Update(void) {}

void FillArenaStatus(int p) { gCurrentArenaMaster->FillStatus(p); }

void DrawArenaOverlay(int player) { gCurrentArenaMaster->DrawOverlay(player); }

void GameMode::DrawOverlay(int p) const {}

void DrawArenaReplayOverlay(int player) { gCurrentArenaMaster->DrawReplayOverlay(player); }

int GetArenaOverlayFlags(int player) { return gCurrentArenaMaster->GetOverlayFlags(player); }

int GameMode::GetOverlayFlags(int p) { return 0; }

void StartGreenFlag(void) {
    gGreenFlagStarted = 1;
    gCurrentArenaMaster->OnGreenFlag();
}

int HasGreenFlagStarted(void) { return gGreenFlagStarted; }

int IsPlayerDrivingCar(int car) {
    if (IsTutorialDone(car)) {
        return 0;
    }
    return gCurrentArenaMaster->IsPlayerDriving(car);
}

int IsCarRacing(int car) { return gCurrentArenaMaster->IsCarRacing(car) && !GetTutorialTaskState(); }

int IsArenaDone(void) { return gCurrentArenaMaster->IsDone(); }

void HandleCarContact(int car, int other_car, int contact, int hit) { gCurrentArenaMaster->OnCarContact((RaceCarRec*)car, (RaceCarRec*)other_car, (void*)contact, (const f32*)hit); }

void NotifyCarsCollided(int a, int b) { gCurrentArenaMaster->Collide(a, b); }

int HandleCarRespawn(int a, int b, int c) {
    if (QueryTutorialTask(a, b, c)) {
        return 1;
    }
    return gCurrentArenaMaster->GetStartPosition((Respawn*)a, b, c);
}

void RespawnArenaCar(int car) { gCurrentArenaMaster->RespawnCar(car); }

void ApplyDamageFactor(int car, PlayerLook* look) {
    gCurrentArenaMaster->AdjustDamage(car, look);
    look->damage_tweak *= damageFactor;
    CareerAdjustDamage(car, look);
}

int FillArenaResults(RaceStandings* results) {
    gCurrentArenaMaster->FillResults(results);
    return gCurrentArenaMaster->UsesDefaultResults() == 0;
}

void LockArenaResults(void) { gCurrentArenaMaster->LockResults(); }

void UnlockArenaResults(void) { gCurrentArenaMaster->UnlockResults(); }

int HandleMasterKey(int p, int key) {
    if (HandleTutorialKey(p, key)) {
        return 1;
    }
    return gCurrentArenaMaster->HandleKey(p, key);
}

int GameMode::HandleKey(int p, int key) { return 0; }

int DrawArenaPostRace(void) { return gCurrentArenaMaster->DrawPostRace(); }

void DrawArenaModels(void) { gCurrentArenaMaster->DrawModels(); }

void DrawArenaEffects(void) { gCurrentArenaMaster->DrawEffects(); }

int DrawArenaPreRace(void) { return gCurrentArenaMaster->DrawPreRace(); }

int DrawArenaIntro(int player) { return gCurrentArenaMaster->DrawIntro(player); }

int DrawArenaTimesPage(void) {
    if (IsTutorialTaskActive()) {
        DrawTutorial();
        return 1;
    }
    return gCurrentArenaMaster->DrawTimesPage();
}

f32 GetArenaIntroTime(void) {
    if (IsTutorialTaskActive()) {
        return GetTutorialTime();
    } else {
        return gCurrentArenaMaster->GetIntroTime();
    }
}

int HasArenaPostRace(void) { return gCurrentArenaMaster->HasPostRace(); }

int HasArenaPreRace(void) { return gCurrentArenaMaster->HasPreRace(); }

int GetMasterRespawn(int a, int b, int c) { return gCurrentArenaMaster->GetRespawn(a, (Respawn*)b, c); }

f32 GetCarRumbleLevel(int i) { return gCarRumbleLevels[i]; }

void SetCarRumbleLevel(int car_index, f32 rumble) { gCarRumbleLevels[car_index] = rumble; }

void DrawArenaPage(void) { gCurrentArenaMaster->DrawPage(); }

void EnterArenaPage(void) { gCurrentArenaMaster->EnterPage(); }

void LeaveArenaPage(void) { gCurrentArenaMaster->LeavePage(); }

void UpdateArenaPage(void) { gCurrentArenaMaster->UpdatePage(); }

int HandleArenaPageKey(int p) { return gCurrentArenaMaster->HandlePageKey(p); }

int HasArenaFinishDelayElapsed(void) { return gTimeSinceArenaDone > 4.0f; }

int IsArenaOver(void) { return gTimeSinceArenaDone > 4.0f; }

}  // extern "C"

int GameMode::Collide(int a, int b) { return AwardsCarCollision(a, b, 2); }

int GameMode::IsPlayerDriving(int car) {
    if (gGreenFlagStarted) {
        return CanDriveCar(car);
    }
    return 0;
}

int GameMode::IsCarRacing(int car) {
    if (gGreenFlagStarted) {
        return IsCarActive(car);
    }
    return 0;
}

void GameMode::RespawnCar(int car) { TeleportCarToTrack(car); }

void GameMode::RespawnCarNearPlace(int car_index, int place) { TeleportCarNearPlace(car_index, place); }

void GameMode::FillDefaultResults(RaceStandings* results) { InitializeDeitySnapshot(results); }

void* GameMode::CreateSubTaskMgr(void) { return CreateSubTaskManager(0); }
