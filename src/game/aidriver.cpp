// AI race setup and driver factories (0x8013471C-0x80135278): reads the event's "ai" tunables (green
// flag distance, pit speed), creates per-car AI info, formats car numbers, and builds the driver object
// behind each local car (AI, arena, park or null). Names are guesses.
// Entry points: InitRaceAi / ResetRaceAi and CreateAICar ("LocalCar (ai)"), which builds an AIDriver,
// ParkDriver, the event type's own arena driver or a NullDriver.
// Talks to: aicar, playcar, orbit, catchupval, proxer, valtable (event tables).
#include "game/common.h"
#include "game/moduletag.h"
#include "game/units.h"
#include "game/buildquery.h"
#include "game/racesetup.h"
#include "game/proxer.h"
#include "game/gamemode.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/springcar.h"

extern "C" {
int sprintf(char* s, const char* fmt, ...);
char* strcpy(char* d, const char* s);
double atof(const char* s);
void DebugPrint(const char* fmt, ...);  // debug print
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
void SetDroneSpeedSettings(void* cars, void* race);
f32 GetCenterLineLength(void);
void CreateProxer(s32 count);
void fn_80139044(int* p);
void CalculateCatchupValues(s32 count);
void InitializeOrbitParameters(s32 count, void* cars, void* extra);
void OnAiGridSetup(int n);
void fn_8015F554(void);
void LoadGradeSchedule(void);
void fn_80160AE4(void);
void FreeAiObstacles(void);
void OnAiRaceDataFreed(void);
void ClearAiSkillActive(void);
void FreeOrbit(void);
void DestroyProxer(void);
void ResetCatchupState(void);
void ResetOrbit(void);
void BuildProxer(void);
void OnAiRaceReset(void);
void OnAiCarActivated(s32 idx);
void fn_8013A204(s32 idx);
void TickCatchup(void);
void UpdateOrbitPositions(void);
u8* GetRaceCarRec(int i);
u32 GetPhysicsFlags(void);
u8* GetCurrentPhobMsg(void);
void SetCarBrake(void* car, f32 v);
void SetCarThrottle(void* car, f32 v);
void SetCarSteering(void* car, f32 v);
}


class IDriver;
extern "C" GameMode* GetGameMode(void);
void* operator new(size_t size, const char* tag);

#include "game/aigrid.h"

struct AIRace {
    u8 pad0[0x20];
    AIGrid grid;   // offset 0x20
    u8 extra[4];   // offset 0x3E4
};

struct AICarInfo {
    AICarInfo(s32 i);
    ~AICarInfo(void) {}
    s32 idx;    // offset 0x0
    u8 active;  // offset 0x4
};

#include "game/idriver.h"
#include "game/eventtype.h"
#include "game/cartypes.h"

// Defined in aicar.cpp (its key function ~AIDriver and the table live there); same overrides declared here.
class AIDriver : public IDriver {
public:
    AIDriver(void);
    virtual ~AIDriver(void);
    virtual void Init(void* car, void* q);
    virtual u32 Flags(void);
    virtual void Connect(void);
    virtual void Stop(void);
    virtual void Reset(void);
    virtual void OnHit(const RVec3* dir, RVec3* b, int kind, u8* other);
    virtual void OnImpulse(const RVec3* pt, RVec3* imp, int a, u8* other);
    virtual void OnPlaced(void);
    u8 pad[0x308];
};

class NullDriver : public IDriver {
public:
    virtual ~NullDriver(void);
    virtual void Init(void* car, void* q) {}
    virtual void Connect(void) {}
    virtual void Stop(void) {}
};

class ParkDriver : public IDriver {
public:
    ParkDriver(bool f) { flag = f; }
    virtual ~ParkDriver(void);
    virtual void Init(void* car, void* q) { SetCar(car); }
    virtual void SetCar(void* c) { car = c; }
    virtual void Connect(void) {
        SetCarBrake(car, 1.0f);
        SetCarThrottle(car, 0.0f);
        SetCarSteering(car, 0.0f);
    }
    virtual void Stop(void) {}
    virtual u32 Flags(void) { return flag ? 0x100 : 0; }

    bool flag;  // offset 0x4
    void* car;  // offset 0x8
};

extern const f32 lbl_80560108;
extern const f32 lbl_8056010C;
extern Proxer* gProxer;  // AI system
extern u32 gPhysicsFrame;

f32 gGreenFlagLon;  // green flag distance
f32 gAiRttGreenFlagLon;  // green flag distance (reverse)
f32 gAiPitSpeed;  // pit speed
ValueNode* gEventAiNode;
s32 gRacingCarCount;  // racing car count
AICarInfo* gAiCarInfos[8];

AICarInfo::AICarInfo(s32 i) {
    idx = i;
    active = 1;
}

extern "C" {
const char* GetEventAiString(const char* key, const char* def);
f32 GetAiTunable(const char* key, f32 def);
int EvaluateBuildQueryCase(int i);
s32 GetCarNumber(int i);
IDriver* CreateAIDriver(void);
IDriver* CreateNullDriver(void);
IDriver* NewParkDriver(void);

void FindEventAINode(void) {
    RaceOpts* ev = GetWorldRaceOpts();
    EventInfo* info = GetEvent(ev->event);
    gEventAiNode = info->node->FindChild("ai");
}

void fn_80134770(void) { gEventAiNode = 0; }

// Stripped by the linker; its literal and constants come first in the pools.
f32 fn_80134770_flag_offset(void) { return Ft(GetAiTunable("flag_offset", 350.0f)); }

static inline f32 DefaultGreenFlag(void) {
    f32 offset = Ft(GetAiTunable("flag_offset", 350.0f));
    return GetCenterLineLength() - offset;
}

void InitRaceAi(AIRace* race) {
    AIGrid* grid = &race->grid;
    int i;
    FindEventAINode();
    for (gRacingCarCount = grid->count; gRacingCarCount > 0 && grid->cars[gRacingCarCount - 1].type == kCarExtra; gRacingCarCount--) {
    }
    SetDroneSpeedSettings(grid, race);
    f32 g = GetAiTunable("greenflag_lon", -1.0f);
    gGreenFlagLon = g;
    if (g < 0.0f) {
        gGreenFlagLon = DefaultGreenFlag();
    }
    gAiPitSpeed = Mph(GetAiTunable("pit_speed", 20.0f));
    DebugPrint("ai: pit_speed = %1.1f mph", gAiPitSpeed / 0.44444445f);
    gAiRttGreenFlagLon = GetAiTunable("rtt_greenflag_lon", GetCenterLineLength() / 2);
    CreateProxer(gRacingCarCount);
    fn_80139044((int*)GetWorldRaceOpts());
    CalculateCatchupValues(gRacingCarCount);
    InitializeOrbitParameters(gRacingCarCount, grid, race->extra);
    for (i = 0; i < grid->count; i++) {
        if (grid->cars[i].type != kCarExtra) {
            gAiCarInfos[i] = new ("AI::AICarInfo") AICarInfo(i);
        }
    }
    OnAiGridSetup(grid->count);
    fn_8015F554();
    LoadGradeSchedule();
}

void FreeAIRaceData(void) {
    int i;
    fn_80160AE4();
    FreeAiObstacles();
    OnAiRaceDataFreed();
    ClearAiSkillActive();
    FreeOrbit();
    for (i = 0; i < 8; i++) {
        if (gAiCarInfos[i]) {
            delete gAiCarInfos[i];
            gAiCarInfos[i] = 0;
        }
    }
    fn_80134770();
    DestroyProxer();
}

void fn_80134994(void) {}

void ResetRaceAi(void) {
    ResetCatchupState();
    ResetOrbit();
    BuildProxer();
    OnAiRaceReset();
}

void ActivateAiCars(void) {
    AICarInfo* p;
    int i;
    for (i = 0; i < 8; i++) {
        p = gAiCarInfos[i];
        if (p) {
            gProxer->Activate(p->idx);
            OnAiCarActivated(p->idx);
            p->active = 1;
        }
    }
}

// PROVISIONAL: original selector/query context and case names are unproven.
// Retail retains this switch skeleton behind an unconditional jump to frame parity.
// An enum local selecting case 1 reproduces that late fold: IRO does not constant-propagate an
// enum-typed local (game/buildquery.h). BuildKind is the shared stand-in type; kBuildDebug here
// supplies its observable value 1, not evidence that this routine implements a debug feature.
// Case definition order also controls the otherwise-extra final return instruction.
int EvaluateBuildQueryCase(int i) {
    BuildKind build = kBuildDebug;
    switch (build) {
    case 2: return 1;
    case 0: return i >= 0 && ((i + gPhysicsFrame) & 1);
    case 1: return gPhysicsFrame & 1;
    default: return 0;
    }
}

// PROVISIONAL retention policy: retail keeps this otherwise-unused stub.
#pragma force_active on
void fn_80134A88(void) {}
#pragma force_active reset

void UpdateAICarStates(void) {
    AICarInfo* p;
    int i;
    for (i = 0; i < gRacingCarCount; i++) {
        p = gAiCarInfos[i];
        if (p) {
            if (p->active) {
                gProxer->Activate(p->idx);
            } else {
                gProxer->Update(p->idx);
            }
            p->active = 0;
            fn_8013A204(p->idx);
        }
    }
    if (EvaluateBuildQueryCase(-1)) {
        gProxer->Process();
    }
    TickCatchup();
    UpdateOrbitPositions();
}

void UpdateProxer(void) { gProxer->UpdateAll(); }

f32 GetAiTunable(const char* key, f32 def) {
    const char* s = GetEventAiString(key, 0);
    if (s) {
        def = atof(s);
    }
    return def;
}

const char* GetEventAiString(const char* key, const char* def) {
    if (gEventAiNode && gEventAiNode->Has(key)) {
        return gEventAiNode->GetValue(key);
    }
    return def;
}

f32 GetAiPitSpeed(void) { return gAiPitSpeed; }

s32 GetCarNumber(int i) {
    if (i >= 0 && i < 8) {
        return *(s32*)(GetRaceCarRec(i) + 0x258);
    }
    return -1;
}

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

char* GetCarNumberString(int i, char* buf) {
    if (i >= 0) {
        FormatCarNumber(GetCarNumber(i), buf);
    } else {
        FormatCarNumber(-40, buf);
    }
    return buf;
}

f32 GetGreenFlagLon(void) {
    if (GetPhysicsFlags() & 0x800) {
        return gAiRttGreenFlagLon;
    }
    return gGreenFlagLon;
}

u32 fn_80134D54(void) {
    GetPhysicsFlags();
    return 0;
}

f32 GetGridStartDistance(void) {
    u32 x = fn_80134D54();
    int n = (gRacingCarCount + 1) / 2;
    return 4.0f + lbl_80560108 * x + n * lbl_8056010C;
}

f32 GetDefaultStartDistance(void) { return 4.0f; }

f32 GetStartDistance(void) {
    if ((GetPhysicsFlags() >> 8) & 1) {
        return GetGridStartDistance();
    }
    return GetDefaultStartDistance();
}

f32 fn_80134E34(f32 d) {
    f32 t = d < 0.0f ? GetStartDistance() : d;
    f32 speed = GetAiPitSpeed();
    return GetGreenFlagLon() - t * speed;
}

IDriver* CreateAIDriver(void) { return new ("AIDriver") AIDriver; }

IDriver* GetArenaDriverByType(u32 type) {
    IDriver* d = GetGameMode()->CreateDriver();
    if (!d) {
        switch (type) {
        case kEventZone:
            d = CreateAIDriver();
            break;
        default:
            DebugPrint("WARNING: No arena driver for type 0x%x", type);
            d = CreateNullDriver();
            break;
        }
    }
    return d;
}

IDriver* GameMode::CreateDriver(void) { return 0; }

void* CreateAICar(void) {
    EventDesc* desc = GetPhysicsRaceOpts();
    IDriver* d;
    bool park = false;
    if (GetCurrentPhobMsg()[0xD8] & 4) {
        park = true;
    }
    if (park) {
        d = NewParkDriver();
    } else if (desc->type & 0x100) {
        d = CreateAIDriver();
    } else if (desc->type & 0x200) {
        d = GetArenaDriverByType(desc->type);
    } else {
        d = CreateNullDriver();
    }
    return new ("LocalCar (ai)") SpringCar((Controller*)d);
}

IDriver* CreateNullDriver(void) { return new ("NullDriver") NullDriver; }

IDriver* CreateParkDriver(void) { return new ("ParkDriver") ParkDriver(false); }

IDriver* NewParkDriver(void) { return new ("ParkDriver") ParkDriver(true); }

// Stripped by the linker.
const char* NewParkDriver_rtt_pack_lon(void) { return GetEventAiString("rtt_pack_lon", 0); }

s32 GetRacingCarCount(void) { return gRacingCarCount; }

}  // extern "C"

ParkDriver::~ParkDriver(void) {}

NullDriver::~NullDriver(void) {}
