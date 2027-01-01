// Race AI set-up and the driver factories (AIDriver itself is aicar.cpp). Once per world (BeginWorld, every mode)
// InitRaceAi reads the event's "ai" tunables and starts: skill (aiskill.cpp), the proxer (proxer.cpp: each truck's
// place along and across the track, each pair's time to close), catch-up (catchupval), orbit (orbit.cpp, the rubber
// band: it scales each computer truck's target speed to hold a place near player 1; off in Crush), an AICarInfo per
// truck (players' too) and the grades' score table (gradesched). FreeAIRaceData frees them at the world's end. Each
// race start (ResetRacePhysics: Retry, Restart, replays too) resets catch-up, orbit and the proxer; each unpaused tick
// UpdateAICarStates updates all three (the proxer's pairs on odd physics frames only). Drivers: CreateAICar gives each
// computer truck an AIDriver (Excite Race, Crush and the Stunts 2 tutorial have some; the Gate (Zone) and Ring
// (Freestyle) challenges are solo, Versus has none). Each human truck's HybridDriver gets one too (playcar.cpp), its AI
// half, driving on the grid, after the finish, for 0.4 s after a respawn and when the player isn't driving. Data: only
// the tutorials' contests have an "ai" node (chal_eves.val: pit_speed 30 mph, the grid's speed); every other event
// takes the defaults (pit speed 20 mph). Unused: NullDriver, ParkDriver (no event type or grid def picks them),
// UpdateProxer (no packet playback), GetGridStartLeadTime (mode flag 0x100: see there). Runs but does nothing: catch-up
// (every 8th tick it measures player 1's gap to the second-place truck; nothing reads it), the green flag's place (its
// one reader, the trackside camera frame, which mode 0x14 never shows, is built at physics init under set-up flag
// 0x800, so from rtt_greenflag_lon), the car number, UpdateRaceAi, empty hooks. Talks to: aicar, playcar, phystask.
#include "game/aistub.h"
#include "game/orbit.h"
#include "game/aiwidth.h"
#include "game/mem.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/phystask.h"
#include "game/carbody.h"
#include "game/aidriver.h"
#include "game/physics.h"
#include "game/idealline.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/units.h"
#include "game/buildquery.h"
#include "game/aigrid.h"
#include "game/proxer.h"
#include "game/gamemode.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/springcar.h"
#include "game/gradesched.h"
#include "game/aiskill.h"
#include "game/catchupval.h"
#include "game/aiobst.h"

class IDriver;

struct AICarInfo {
    AICarInfo(s32 i);
    // Race cleanup deletes the per-car record without any separate work for its index or active flag.
    ~AICarInfo(void) {}
    s32 idx;    // offset 0x0
    // The next UpdateAICarStates activates this car in the proxer instead of updating it, then clears this.
    u8 active;  // offset 0x4
};

#include "game/idriver_inl.h"
#include "game/eventtype.h"
#include "game/cartypes.h"

// Defined in aicar.cpp (its key function ~AIDriver and the table live there); same overrides declared here.
#include "game/aicar.h"

// Unused: (see top) every event type gives its trucks an AIDriver, so no factory makes this.
class NullDriver : public IDriver {
public:
    // All four event types bypass this driver, whose setup ignores the car and description.
    virtual void Init(CarBody* car, CarDesc* desc) {}
    // No shipped event connects the null driver. It would leave the controls untouched.
    virtual void Connect(void) {}
    // Unused because no shipped event installs this driver. Stopping it would do nothing.
    virtual void Stop(void) {}
};

// Unused: (see top) no grid def has flag 4 and every event type is a race or Zone. It would set full brake, no
// throttle and no steering when connected. Its flags are 0x100 when it is made with true.
class ParkDriver : public IDriver {
public:
    // Neither factory runs in shipped races. Only the parked AI variant would report flag 0x100.
    ParkDriver(bool f) { flag = f; }
    // Setup would save the body for braking on connection and ignore the description.
    virtual void Init(CarBody* car, CarDesc* desc) { SetCar(car); }
    // No shipped car takes this controller. Rebinding it would change which car receives the brake input.
    virtual void SetCar(CarBody* c) { car = c; }
    // Applies full brake, releases the throttle and centers steering when the parked driver connects.
    virtual void Connect(void) {
        car->SetBrake(1.0f);
        car->SetThrottle(0.0f);
        car->SetSteering(0.0f);
    }
    // The parked controller is never selected. Stopping it would leave its full brake input in place.
    virtual void Stop(void) {}
    // NewParkDriver's would return 0x100, CreateParkDriver's zero.
    virtual u32 Flags(void) { return flag ? 0x100 : 0; }

    // Set by NewParkDriver, clear for CreateParkDriver; Flags returns 0x100 when it is set.
    bool flag;  // offset 0x4
    CarBody* car;  // offset 0x8
};

extern const f32 kGridStartLeadFactor;
extern const f32 kGridRowStartDelay;

f32 gGreenFlagLon;  // green flag distance
f32 gAiRttGreenFlagLon;  // green flag distance (reverse)
f32 gAiPitSpeed;  // pit speed
ValueNode* gEventAiNode;
s32 gRacingCarCount;  // racing car count
AICarInfo* gAiCarInfos[kRaceCarSlots];

// Stores the grid index and marks the AI car record active.
AICarInfo::AICarInfo(s32 i) {
    idx = i;
    active = 1;
}

const char* GetEventAiString(const char* key, const char* def);
s32 GetCarNumber(int i);
IDriver* CreateNullDriver(void);
IDriver* NewParkDriver(void);

// The "ai" child of the event's contest node; only the 4 tutorials' contests have one (chal_eves.val base_contest).
void FindEventAINode(void) {
    RaceOpts* ev = GetWorldRaceOpts();
    EventInfo* info = GetEvent(ev->event);
    gEventAiNode = info->node->FindChild("ai");
}

// Drops the event's AI settings at race teardown so later lookups fall back to their defaults.
void ClearEventAiNode(void) { gEventAiNode = 0; }

// Stripped by the linker.
f32 GetGreenFlagOffset(void) { return Ft(GetAiTunable("flag_offset", 350.0f)); }

// Returns center line length minus the converted flag_offset, which defaults to 350 feet.
static inline f32 DefaultGreenFlag(void) {
    f32 offset = Ft(GetAiTunable("flag_offset", 350.0f));
    return GetCenterLineLength() - offset;
}

// BeginWorld, once per world: finds the event's "ai" node, counts the racing cars (the grid less trailing extras; no US
// car is one), sets the drone speed (skill) settings, then reads greenflag_lon (default, also for a negative value:
// the centre line length minus flag_offset, 350 ft), pit_speed (default 20 mph) and rtt_greenflag_lon (default half
// the centre line length). Then makes the proxer, catch-up and orbit, one AICarInfo per car that is not an extra, and
// loads the grade table. The width, grid and obstacle calls are empty (the obstacles are built by physcol).
void InitRaceAi(RaceSetup* race) {
    const RaceCars* grid = &race->cars;
    int i;
    FindEventAINode();
    for (gRacingCarCount = grid->count; gRacingCarCount > 0 && grid->defs[gRacingCarCount - 1].type == kCarExtra;
         gRacingCarCount--) {
    }
    SetDroneSpeedSettings(grid, race);
    f32 g = GetAiTunable("greenflag_lon", -1.0f);
    gGreenFlagLon = g;
    if (g < 0.0f) {
        gGreenFlagLon = DefaultGreenFlag();
    }
    gAiPitSpeed = Mph(GetAiTunable("pit_speed", 20.0f));
    DebugPrint("ai: pit_speed = %1.1f mph", gAiPitSpeed / Mph(1.0f));
    gAiRttGreenFlagLon = GetAiTunable("rtt_greenflag_lon", GetCenterLineLength() / 2);
    CreateProxer(gRacingCarCount);
    AiWidthBeginRace(GetWorldRaceOpts());
    CalculateCatchupValues(gRacingCarCount);
    InitializeOrbitParameters(gRacingCarCount, grid->defs, &race->opts);
    for (i = 0; i < grid->count; i++) {
        if (grid->defs[i].type != kCarExtra) {
            gAiCarInfos[i] = new ("AI::AICarInfo") AICarInfo(i);
        }
    }
    OnAiGridSetup(grid->count);
    AiObstaclesBeginRace();
    LoadGradeSchedule();
}

// Race AI clean-up at the world's end (WorldEndCommon): calls EndGradeSchedule and frees the AI obstacles, orbit,
// AICarInfos and proxer; clears gAiSkillActive and gEventAiNode.
void FreeAIRaceData(void) {
    int i;
    EndGradeSchedule();
    FreeAiObstacles();
    OnAiRaceDataFreed();
    ClearAiSkillActive();
    FreeOrbit();
    for (i = 0; i < kRaceCarSlots; i++) {
        if (gAiCarInfos[i]) {
            delete gAiCarInfos[i];
            gAiCarInfos[i] = 0;
        }
    }
    ClearEventAiNode();
    DestroyProxer();
}

// Runs but does nothing: UpdateWorld calls it each frame; physics drives the AI (UpdateAICarStates, and aicar.cpp).
void UpdateRaceAi(void) {}

// ResetRacePhysics (each race start, Retry, Restart, replay): resets catch-up and orbit, rebuilds the proxer (every car
// tracked again) and calls the empty OnAiRaceReset.
void ResetRaceAi(void) {
    ResetCatchupState();
    ResetOrbit();
    BuildProxer();
    OnAiRaceReset();
}

// ResetRacePhysics: activates every car's proxer record (players too: position taken, speeds cleared) and marks it
// active, so the next UpdateAICarStates activates it again.
void ActivateAiCars(void) {
    AICarInfo* car_info;
    int i;
    for (i = 0; i < kRaceCarSlots; i++) {
        car_info = gAiCarInfos[i];
        if (car_info) {
            gProxer->Activate(car_info->idx);
            OnAiCarActivated(car_info->idx);
            car_info->active = 1;
        }
    }
}

// Always gPhysicsFrame & 1: the local is always kBuildDebug (1; only a value, not a debug feature), so only case 1
// runs, though the game keeps the others. Its two users act only on odd physics frames: UpdateAiDrivers (aicar.cpp;
// it runs no driver on even ones) and UpdateAICarStates (the proxer's Process).
int IsAiUpdateFrame(int i) {
    BuildKind build = kBuildDebug;
    switch (build) {
    case 0: return i >= 0 && ((i + gPhysicsFrame) & 1);
    case 1: return gPhysicsFrame & 1;
    case 2: return 1;
    default: return 0;
    }
}

// Each unpaused physics tick (phystask): for each racing car, activates it in the proxer if it is marked active, else
// updates it, then clears the mark. On odd physics frames it then runs the proxer's Process; it always ticks catch-up
// and updates the orbit positions.
void UpdateAICarStates(void) {
    AICarInfo* car_info;
    int i;
    for (i = 0; i < gRacingCarCount; i++) {
        car_info = gAiCarInfos[i];
        if (car_info) {
            if (car_info->active) {
                gProxer->Activate(car_info->idx);
            } else {
                gProxer->Update(car_info->idx);
            }
            car_info->active = 0;
            OnAiCarDeactivated(car_info->idx);
        }
    }
    if (IsAiUpdateFrame(-1)) {
        gProxer->Process();
    }
    TickCatchup();
    UpdateOrbitPositions();
}

// Unused: packet playback never runs (physreplay.cpp). It would update every car's proximity data in one call.
void UpdateProxer(void) { gProxer->UpdateAll(); }

// The number the event's ai node gives for key, else def.
f32 GetAiTunable(const char* key, f32 def) {
    const char* text = GetEventAiString(key, 0);
    if (text) {
        def = atof(text);
    }
    return def;
}

// Returns the event AI node's value for the key, or the supplied default if the node or key is absent.
const char* GetEventAiString(const char* key, const char* def) {
    if (gEventAiNode && gEventAiNode->Has(key)) {
        return gEventAiNode->GetValue(key);
    }
    return def;
}

// Supplies the rolling grid speed for AI targets, initial car velocity and trackside camera placement.
f32 GetAiPitSpeed(void) { return gAiPitSpeed; }

// The driver number of car slot i; -1 for a slot out of range.
s32 GetCarNumber(int i) {
    if (i >= 0 && i < kRaceCarSlots) {
        return GetRaceCarRec(i)->def.driver;
    }
    return -1;
}

// Formats "#%3d" for n of 0 or more, "#GST" for -20 (no driver has it), and "#---" for any other negative number.
char* FormatCarNumber(int n, char* buf) {
    if (n >= 0) {
        sprintf(buf, "#%3d", n);
    } else {
        switch (n) {
        case -20:
            strcpy(buf, "#GST");
            break;
        default:
            strcpy(buf, "#---");
            break;
        }
    }
    return buf;
}

// AIDriver::Init formats car slot i's driver number into buf via FormatCarNumber, or passes -40 ("#---") when i is
// negative. Runs but does nothing: nothing reads AIDriver::name.
char* GetCarNumberString(int i, char* buf) {
    if (i >= 0) {
        FormatCarNumber(GetCarNumber(i), buf);
    } else {
        FormatCarNumber(-40, buf);
    }
    return buf;
}

// The rtt_ green flag distance (rtt_greenflag_lon) when physics flag 0x800 is set, else the normal one. 0x800 is on
// from BeginPhysicsInit until the first race mode applies (RunRace's 0x1200). The one use, the trackside camera frame,
// is built in between (InitializeRacePhysics), so the normal one is never read.
f32 GetGreenFlagLon(void) {
    if (GetPhysicsFlags() & 0x800) {
        return gAiRttGreenFlagLon;
    }
    return gGreenFlagLon;
}

// Calls GetPhysicsFlags but ignores its result and always returns zero extra grid lead.
u32 GetGridStartExtraLead(void) {
    GetPhysicsFlags();
    return 0;
}

// Unused: only GetStartLeadTime calls it, with physics flag 0x100, which is never on: BeginPhysicsInit sets 0x2800 or
// 0x2C00, and StartPhysicsMode strips 0x100 (only the unplayed interlude's 0x8102 asks for it). 4 plus the extra lead
// (always 0) times kGridStartLeadFactor plus (racing cars + 1) / 2 times kGridRowStartDelay (4 s a row).
f32 GetGridStartLeadTime(void) {
    u32 x = GetGridStartExtraLead();
    int n = (gRacingCarCount + 1) / 2;
    return 4.0f + kGridStartLeadFactor * x + n * kGridRowStartDelay;
}

// Trackside camera setup uses four seconds of grid travel. Physics flag 0x100 stays clear.
f32 GetDefaultStartLeadTime(void) { return 4.0f; }

// The grid start lead time when physics flag 0x100 is set, else 4.
f32 GetStartLeadTime(void) {
    if ((GetPhysicsFlags() >> 8) & 1) {
        return GetGridStartLeadTime();
    }
    return GetDefaultStartLeadTime();
}

// The green flag distance minus the lead time (d, or the start lead time when d is negative) times the pit speed.
// Its one caller, cammgr's InitTracksideCameraFrame (once per world), passes -1: rtt_greenflag_lon - 4 s of pit speed.
f32 GetGridStartLongitude(f32 d) {
    f32 t = d < 0.0f ? GetStartLeadTime() : d;
    f32 speed = GetAiPitSpeed();
    return GetGreenFlagLon() - t * speed;
}

// Creates the driver for opponents or the AI half of a local car, including through the Zone fallback.
IDriver* CreateAIDriver(void) { return new ("AIDriver") AIDriver; }

// The driver the game mode makes; if it makes none, an AI driver for a zone event, else a null driver (with a
// warning). No game mode makes one (GameMode::CreateDriver returns 0) and only Zone calls here: always an AIDriver.
IDriver* GetArenaDriverByType(u32 type) {
    IDriver* driver = GetGameMode()->CreateDriver();
    if (!driver) {
        switch (type) {
        case kEventZone:
            driver = CreateAIDriver();
            break;
        default:
            DebugPrint("WARNING: No arena driver for type 0x%x", type);
            driver = CreateNullDriver();
            break;
        }
    }
    return driver;
}

// The 'ACAR' (computer truck) factory: a parked driver when the car's def flags has flag 4, an AI driver in race
// events, the arena driver when the event type has bit 0x200, else a null driver. In the US game: always an AIDriver.
CollVolume* CreateAICar(void) {
    EventDesc* desc = GetPhysicsRaceOpts();
    IDriver* driver;
    bool park = false;
    if (((CarDesc*)GetCurrentPhobMsg())->def.flags & 4) {
        park = true;
    }
    if (park) {
        driver = NewParkDriver();
    } else if (desc->type & kEventRaceFlag) {
        driver = CreateAIDriver();
    } else if (desc->type & 0x200) {
        driver = GetArenaDriverByType(desc->type);
    } else {
        driver = CreateNullDriver();
    }
    return new ("LocalCar (ai)") SpringCar(driver);
}

// Unused: the fallback for an unrecognized event or arena type. Zone selects a regular AI driver.
IDriver* CreateNullDriver(void) { return new ("NullDriver") NullDriver; }

// Unused: no event type reaches this fallback (BuildLocalPlayerCar). It would give the hybrid a parked driver without
// flag 0x100.
IDriver* CreateParkDriver(void) { return new ("ParkDriver") ParkDriver(false); }

// Unused: no grid entry sets flag 4. This parked driver would apply full brake and report flag 0x100.
IDriver* NewParkDriver(void) { return new ("ParkDriver") ParkDriver(true); }

// Stripped by the linker.
const char* NewParkDriver_rtt_pack_lon(void) { return GetEventAiString("rtt_pack_lon", 0); }

// The grid count minus trailing extra cars (none in the US game), players included; aiskill sizes its ranking by it.
s32 GetRacingCarCount(void) { return gRacingCarCount; }
