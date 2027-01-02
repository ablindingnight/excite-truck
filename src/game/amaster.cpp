// Chooses the rules for the selected event, including where trucks start, how collisions count and what to show.
// Excite Race and Versus share rules. Gate, Ring and Crush each have their own.
// During Tutorial the lesson or lesson list handles buttons before the event, sets the intro length
// and replaces the times page. A lesson can also choose where trucks start. The list supplies no starts.
// When a lesson ends, the game asks the computer to drive. Once the player chooses to continue,
// the game also stops counting the truck as racing while leaving the lesson.
// Resetting race physics restarts the event and any selected lesson, clears the green flag and resets
// the finish clock and each truck's boost glare. Only active trucks count as racing after green.
// Driving is a separate decision. Ring allows driving until the challenge ends. Crush allows it while
// computer trucks remain. The usual test requires the green flag and an active truck.
// Outside interludes each race update runs the event before the tutorial. The finish clock advances
// while the event reports completion and resets otherwise. More than four seconds on that clock
// can end a replay before the last recorded frame.
// The event supplies its own standings. Race cleanup ends Tutorial, releases the event and clears boost glare.
// Unused: a fallback with no race rules would keep every truck active and never finish.
// Talks to: world, phystask, deity, placecar, playcar, betarace, zone, ringchal, crushmaster, tutorial, overlay.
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

// Unused: this fallback would run an event without its own rules. All four supported event types select their own.
class NullArenaMaster : public GameMode {
public:
    // All events set flag 0x200, so shutdown never deletes this fallback master.
    virtual ~NullArenaMaster(void) {}
    // Unused fallback. Returning one would ask the caller to use the default standings.
    virtual int UsesDefaultResults(void) { return 1; }
    // No event selects this master. Its reset would leave all the work to the shared race reset.
    virtual void Reset(void) {}
    // The unused fallback would skip event work on each tick and leave tutorial updates to the caller.
    virtual void Update(void) {}
    // No event installs this fallback. Its activity test would accept every car.
    virtual int IsCarActive(int car) const { return 1; }
    // Unused fallback. Its constant false result would keep the time since completion at zero.
    virtual int IsDone(void) const { return 0; }
    // The unused master would add nothing over the player's racing display.
    virtual void DrawOverlay(int p) const {}
    // Unused master. Would leave the standings untouched for the default snapshot.
    virtual void FillResults(RaceStandings* r) {}
    // No event dispatches here. A results lock would save nothing in this master.
    virtual void LockResults(void) {}
    // This unused master has no result state to release on unlock.
    virtual void UnlockResults(void) {}
    // Unused collision override. It would discard both car indices and skip the normal award notification.
    virtual void Collide(int, int) {}
    // The fallback's four-second intro never supplies the green flag delay.
    virtual f32 GetIntroTime(void) { return 4.0f; }
    // Unused display masks. Would choose 0x160B for multiple players and 0x564B otherwise.
    virtual int GetOverlayFlags(int p) { return (GetNumPlayers() > 1) ? 0x160B : 0x564B; }
    // Only this unused master declares the extra virtual method. No caller reads its constant one.
    virtual int vf100(void) { return 1; }
    // Unused override. Would report player control even before the green flag if the tutorial check allowed it.
    virtual int IsPlayerDriving(int car) { return 1; }
    // Unused override. Would skip the green flag and car activity checks but leave the caller's tutorial exit check.
    virtual int IsCarRacing(int car) { return 1; }
    // Unused even as a query. No caller asks this fallback for its constant zero.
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

// Chooses the rules for Gate, Ring, Excite Race including Versus, or Crush. An unknown type here stops the game.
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

// Prepares the event and tutorial, reads the damage multiplier and clears the green flag and finish clock.
// All supported events select their own rules. The fallback would be used only for a type without arena rules.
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

// Only Excite overrides Load. It reads event data and triggers, then looks for puddles.val, absent in US races.
void LoadArenaMaster(void) { gCurrentArenaMaster->Load(); }

// End Tutorial and release the event rules when the race world closes. Clear each truck's
// boost glare level.
void ShutdownArenaMaster(void) {
    ShutdownTutorialChallenges();
    delete gCurrentArenaMaster;
    gCurrentArenaMaster = NULL;
    for (int i = 0; i < kRaceCarSlots; i++) {
        gCarRumbleLevels[i] = 0.0f;
    }
}

// Returns the current event master for driver, physics and display calls. Shutdown clears the pointer.
GameMode* GetGameMode(void) { return gCurrentArenaMaster; }

// Restart the event and any selected lesson. Clear the green flag, the finish clock and
// each truck's boost glare level.
void ResetMasterState(void) {
    gCurrentArenaMaster->Reset();
    gGreenFlagStarted = 0;
    for (int i = 0; i < kRaceCarSlots; i++) {
        gCarRumbleLevels[i] = 0.0f;
    }
    StartTutorialChallenge();
    gTimeSinceArenaDone = 0.0f;
}

// Update the event, then the lesson. Count one simulation step towards the finish delay
// if the event reports completion. Otherwise start the delay over from zero.
void UpdateArenaMaster(void) {
    gCurrentArenaMaster->Update();
    UpdateTutorial();
    if (gCurrentArenaMaster->IsDone()) {
        gTimeSinceArenaDone += kFrameTime;
    } else {
        gTimeSinceArenaDone = 0.0f;
    }
}

// Every event supplies its own tick update, leaving this empty default unused.
void GameMode::Update(void) {}

// Runs but does nothing: all four events leave the shared physics report unchanged here.
void FillArenaStatus(StatePacket* p) { gCurrentArenaMaster->FillStatus(p); }

// Draws the event's overlay on top of the current player's racing display.
void DrawArenaOverlay(int player) { gCurrentArenaMaster->DrawOverlay(player); }

// Excite replays show the viewed car's results. The other three events reuse their normal overlay.
void DrawArenaReplayOverlay(int player) { gCurrentArenaMaster->DrawReplayOverlay(player); }

// Supplies the player's display flags. Only Excite varies them for tutorials and player count.
int GetArenaOverlayFlags(int player) { return gCurrentArenaMaster->GetOverlayFlags(player); }

// Marks the race as started. None of the four events adds any work at the green flag here.
void StartGreenFlag(void) {
    gGreenFlagStarted = 1;
    gCurrentArenaMaster->OnGreenFlag();
}

// Reports whether the green flag has been signalled since reset for Excite car updates and two event finish tests.
int HasGreenFlagStarted(void) { return gGreenFlagStarted; }

// False once the tutorial is done; otherwise the master decides.
int IsPlayerDrivingCar(int car) {
    if (IsTutorialDone()) {
        return 0;
    }
    return gCurrentArenaMaster->IsPlayerDriving(car);
}

// Requires a green flag and an active car, and rejects cars while a tutorial task is leaving.
int IsCarRacing(int car) { return gCurrentArenaMaster->IsCarRacing(car) && !IsTutorialTaskLeaving(); }

// Reports event completion to the music code, which checks the replay screen separately.
int IsArenaDone(void) { return gCurrentArenaMaster->IsDone(); }

// Forwards both cars, the contact position and the hit vector to the current arena master's contact handler.
void HandleCarContact(CarBody* car, CarBody* other_car, const ValVec3* contact, const ValVec3* hit) {
    gCurrentArenaMaster->OnCarContact(car, other_car, contact, hit);
}

// Unused: ApplyCarImpactDamage calls it only under event flag 0x4000, which no shipped event has. Empty award.
void NotifyCarsCollided(int a, int b) { gCurrentArenaMaster->Collide(a, b); }

// Choose a truck's start during setup and on each race physics reset. Returning to the track mid-race is separate.
// Use the lesson's start if it supplies one. Otherwise Gate, Ring or Crush can supply a start.
// If neither does, the game uses the grid for racing.
// Runs but does nothing: without either start, the resets at race setup and after a race space trucks 20 m apart along
// the center line. Another reset replaces those positions before the next tick, or the race session ends.
// Unused: freezing the simulation would bypass both requests. The game never requests a freeze.
int HandleCarRespawn(Respawn* out, int car, int mode) {
    if (QueryTutorialTask(out, car, mode)) {
        return 1;
    }
    return gCurrentArenaMaster->GetStartPosition(out, car, mode);
}

// A stuck player can request a return to the track in Excite or Freestyle. The airlift call is disabled.
void RespawnArenaCar(int car) { gCurrentArenaMaster->RespawnCar(car); }

// Runs but does nothing: the event and career adjustments are empty and US events leave the damage
// multiplier at one.
void ApplyDamageFactor(int car, PlayerLook* look) {
    gCurrentArenaMaster->AdjustDamage(car, look);
    look->damage_tweak *= damageFactor;
    CareerAdjustDamage(car, look);
}

// Fills the standings and reports success. All four supported events provide their own results.
int FillArenaResults(RaceStandings* results) {
    gCurrentArenaMaster->FillResults(results);
    return gCurrentArenaMaster->UsesDefaultResults() == 0;
}

// After the shared lock is set, only Zone also sets a private flag that no code reads.
void LockArenaResults(void) { gCurrentArenaMaster->LockResults(); }

// Mirrors the shared unlock in Zone's unused flag. Other events have no extra unlock work.
void UnlockArenaResults(void) { gCurrentArenaMaster->UnlockResults(); }

// Returns 1 if the tutorial handles the key. Otherwise returns the current arena master's result.
int HandleMasterKey(int p, u16 key) {
    if (HandleTutorialKey(p, key)) {
        return 1;
    }
    return gCurrentArenaMaster->HandleKey(p, key);
}

// Unused: would ask the event to draw its post-race overlay. No event requests one, and the default
// response would end the overlay on its first draw.
int DrawArenaPostRace(void) { return gCurrentArenaMaster->DrawPostRace(); }

// Draws Freestyle arena models. Excite would draw coin pickups here, but no US event sets coin_file.
void DrawArenaModels(void) { gCurrentArenaMaster->DrawModels(); }

// Runs event effects between car lights and the lap banner. Freestyle also updates rings here if nobody is stuck.
void DrawArenaEffects(void) { gCurrentArenaMaster->DrawEffects(); }

// Unused pre-race overlay call. The inherited zero would mark its intro drawing finished.
int DrawArenaPreRace(void) { return gCurrentArenaMaster->DrawPreRace(); }

// Draws the player's event intro. Every event returns one, so the caller skips the dash helper.
int DrawArenaIntro(int player) { return gCurrentArenaMaster->DrawIntro(player); }

// Unused: would show the current Tutorial task or its results in place of the times page.
// Outside Tutorial, Excite Race would suppress the page without drawing anything. The other events
// would leave the game to draw the times page itself. In practice, all four event types and multiplayer
// skip this page entirely.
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

// Always false. The overlay set omits the special post-race screen and still supplies results.
int HasArenaPostRace(void) { return gCurrentArenaMaster->HasPostRace(); }

// Every event declines the separate pre-race overlay. Its regular intro is already allocated.
int HasArenaPreRace(void) { return gCurrentArenaMaster->HasPreRace(); }

// Ask the event where to return a truck to the track. Ring clears the truck's stuck status.
// If the current set has return points and the truck has triggered the current point, Ring uses
// the next point or repeats the last one. Otherwise Ring leaves the choice to the game.
int GetMasterRespawn(int car, Respawn* out, int mode) { return gCurrentArenaMaster->GetRespawn(car, out, mode); }

// Reads the truck's boost glare level for the camera and for the next physics step. The camera shows
// as little as half of it when the view is angled away from the truck's front-to-back line.
f32 GetCarRumbleLevel(int i) { return gCarRumbleLevels[i]; }

// Stores the truck's new boost glare level. It rises towards full while the truck is boosting with the gas
// held and falls towards zero otherwise. A complete rise or fall takes half a second.
void SetCarRumbleLevel(int car_index, f32 rumble) { gCarRumbleLevels[car_index] = rumble; }

// Unused: the separate event page would draw nothing. The game never selects it.
void DrawArenaPage(void) { gCurrentArenaMaster->DrawPage(); }

// Unused: entering the separate event page would do no setup.
void EnterArenaPage(void) { gCurrentArenaMaster->EnterPage(); }

// Unused: leaving the separate event page would do no cleanup.
void LeaveArenaPage(void) { gCurrentArenaMaster->LeavePage(); }

// Unused: the separate event page would have nothing to update.
void UpdateArenaPage(void) { gCurrentArenaMaster->UpdatePage(); }

// Unused: the separate event page would leave every button for normal input handling.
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
