// Car body (0x8018185C-0x8018BFA0): the truck's chassis, suspension and wheel setup ("Chassis",
// "Front", "Rear", "susp_y", "squishy", "car_box", "car-volume"), terrain morph kicks and the
// per-car tuning accessors. Mostly typed; a few raw offsets remain. Names are guesses apart from
// the strings.
// CarBody is 0x2700 bytes. Each tick StepCarBodies runs the AI drivers, then every car's pre-step, the
// mass lists and the rigid-body integrator, then applies drag, boost and air control; the player's truck
// (type tag PCAR) gets its own steering response and speed limiting.
// Talks to: rigid, masslist, unk_801BD620 (integrator), aicar, cardmg, sphcoll, carsnd, playcar.
#include "game/rigid.h"
#include "game/common.h"
#include "game/csreplay.h"
#include "game/interlude.h"
#include "game/tutorial.h"
#include "game/carrival.h"
#include "game/phystask.h"
#include "game/random.h"
#include "game/loading.h"
#include "game/tunedash.h"
#include "game/popup.h"
#include "game/heightfld.h"
#include "game/ground.h"
#include "game/water.h"
#include "game/model.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/tadds.h"
#include "game/tscale.h"
#include "game/clamp01.h"
#include "game/moduletag.h"
#include "game/halfblack.h"
#include "game/red.h"
#include "game/carsound.h"
#include "game/plainvec.h"
#include "game/floatval.h"
#include "game/rvec.h"
#include "game/upcross.h"
#include "game/corner.h"

#include "game/raceopts.h"
#include <revolution/MTX/vec.h>
#include "game/collvol.h"

#include "game/carbody.h"
#include "game/carmesh.h"
#include "game/carelem.h"
#include "game/cargear.h"
#include "game/deity.h"
#include "game/idealline.h"
#include "game/rmtx.h"
#include "game/shapes.h"
#include "game/gamedb.h"
#include <string.h>
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/groundvis.h"
#include "game/psys.h"
#include "game/units.h"
#include <math.h>
#include "game/lerpmtx.h"
#include "game/eventtype.h"
#include "game/cartypes.h"


template <class O, class P, class V> static inline void CbProbe(O* a, O* b, const P* pos, const V* vel, f32 ka, f32 kb) { a->x = pos->x + vel->x * ka; a->y = pos->y + vel->y * ka; a->z = pos->z + vel->z * ka; b->x = pos->x + vel->x * kb; b->y = pos->y + vel->y * kb; b->z = pos->z + vel->z * kb; }
static inline f32 CbAdd(f32 a, f32 b) { return a + b; }
static inline f32 CbSub(const f32& a, const f32& b) { f32 r = a - b; return r; }  // name unproven

#define F32(p, o) (*(f32*)((u8*)(p) + (o)))
#define U32(p, o) (*(u32*)((u8*)(p) + (o)))

// The game mode (GetGameMode, GameMode family: destructor at 0x08), reached through slot 0xCC.
class VBig {
public:
    virtual ~VBig(void);
    virtual void s0C(void);
    virtual void s10(void);
    virtual void s14(void);
    virtual void s18(void);
    virtual void s1C(void);
    virtual void s20(void);
    virtual void s24(void);
    virtual void s28(void);
    virtual void s2C(void);
    virtual void s30(void);
    virtual void s34(void);
    virtual void s38(void);
    virtual void s3C(void);
    virtual void s40(void);
    virtual void s44(void);
    virtual void s48(void);
    virtual void s4C(void);
    virtual void s50(void);
    virtual void s54(void);
    virtual void s58(void);
    virtual void s5C(void);
    virtual void s60(void);
    virtual void s64(void);
    virtual void s68(void);
    virtual void s6C(void);
    virtual void s70(void);
    virtual void s74(void);
    virtual void s78(void);
    virtual void s7C(void);
    virtual void s80(void);
    virtual void s84(void);
    virtual void s88(void);
    virtual void s8C(void);
    virtual void s90(void);
    virtual void s94(void);
    virtual void s98(void);
    virtual void s9C(void);
    virtual void sA0(void);
    virtual void sA4(void);
    virtual void sA8(void);
    virtual void sAC(void);
    virtual void sB0(void);
    virtual void sB4(void);
    virtual void sB8(void);
    virtual void sBC(void);
    virtual void sC0(void);
    virtual void sC4(void);
    virtual void sC8(void);
    virtual int sCC(s32 id);
};

// Two tuning values set together.
struct F32Pair {
    f32 a;  // offset 0x0
    f32 b;  // offset 0x4
};

// CbVec: rvec.h's RVec3.

struct CollShape;


// A 12-word body pose.
struct CbPose {
    u32 w[12];
};

struct BodyDesc;

struct RPacket;
struct BodyState;

extern "C" {
void ResetCarBody(CarBody* car);
void ScaleSphereGroup(CollShape* group, f32 s);
void ApplyCarSetup(CarBody* car);
CarMesh* LoadCarMesh(const char* name);
s32 CreatePSysObjFromDesc(const void*);  // const PSysDesc*
s32 CreatePSysObj(s32 a, s32 b, s32 c);
}


// The car body's tuning: the live bodies, then the landing, drive and heat (boost) tunables.
struct LandingTune {
    f32 v[10];
    void Reset(void) {
        v[0] = 2.5f;
        v[1] = 2.0f;
        v[2] = 0.5f;
        v[3] = 1.0f;
        v[6] = 2.0f;
        v[7] = 180.0f;
        v[8] = 100.0f;
        v[4] = 0.975f;
        v[5] = 0.975f;
    }
};

struct DriveTune {
    f32 v[8];
    void Reset(void) {
        v[0] = 6.0f;
        v[1] = 1.0f;
        v[2] = 2.0f;
        v[3] = 1.0f;
        v[6] = 1.5f;
        v[7] = 180.0f;
        v[4] = 0.975f;
    }
};

struct HeatTune {
    f32 v[16];
    void Reset(f32 burn, int e3) {
        v[0] = 0.05f * (e3 ? 1.5f : 1.0f);
        v[1] = 0.1f * (e3 ? 1.5f : 1.0f);
        v[2] = 2.0f;
        v[3] = burn;
        v[4] = 1.0f;
        v[5] = 3.7f;
        v[6] = 0.625f;
        v[7] = 0.0f;
        v[8] = 6.25f;
        v[10] = 0.5f;
        v[9] = 1.0f;
        v[11] = 145.0f;
        v[12] = 1.0f;
        v[14] = 1.0f;
        v[15] = 0.5f;
        v[13] = 170.0f;
    }
};


extern "C" {
void fn_8018C510(void);
void ClearLooseWheels(void);
void FreeMassList(void);
void SetMassListFlag(s32 car, u8 a);
int IsCarFinished(s32 car);
void DeletePSysObj(u8* p);
void ReleaseCarMesh(CarMesh* p);
void DrawPSysSticks(u8* p, f32* m);
f32 fn_80181AEC(void);
void UpdateFlappingParts(CarBody* car);
void CreateCarElemMgr(void);
f32 GetCarStateTime(CarStateBlock* state);
void FadeCarStateColors(CarStateBlock* state, f32 v);
int GetPostRaceMode(void);
void AllocMassLists(int n);
void ResetLooseWheels(void);
void RegisterCarBodyTunables(void);
void AddTuneSwitch(const char* name, u8* flag);
void fn_8018C50C(void);
void SaveDamageState(CarBody* car, CarState* q);
void StoreCarState(CarStateBlock* state, const CarState* q);
void CopyCarStateBlock(const CarStateBlock* block, CarState* q);
VBig* GetGameMode(void);
void CreateCarGearMgr(void);
void AddMassListCar(void);
}

CarBody* gCarBodies[8];             // the live car bodies (aicar and betarace read them too)
static LandingTune landingTune;  // 0x80434908
static DriveTune driveTune;      // 0x80434930
static HeatTune heatTune;        // 0x80434950
extern u8 gHeatMode;
extern f32 gPhysicsTime;
extern F32Pair gTurboTimes;
extern CarGear* gCarGears;
extern s32 gCarBodyCount;
extern s32 lbl_8055E4D4;
f32 lbl_8055A3A0 = 1.0f;  // physics writes it
f32 gOffroadSpeedFactor = 0.9f;  // offroad speed factor
f32 gWaterSpeedFactor = 0.9f;  // water speed factor
u8 gEnableStalling = 1;      // enable stalling
f32 lbl_8055A3B0 = 1.5f;
u8 gEnableAirSpin = 1;

extern f32 __float_epsilon[];  // FLT_EPSILON

static inline int Positive(f32 x) { return x > __float_epsilon[0]; }
static inline int NearZero(f32 x) {
    return FAbs(x) <= __float_epsilon[0];
}

s32 gCarBodyCount;
s32 lbl_8055E4D4;
f32 gAirGravityScale;
F32Pair gTurboTimes;
f32 lbl_8055E4E8[2];
f32 gBadLandingBounceTime;
u8 gHeatMode;
u8 lbl_8055E4F5;
u8 gCarHardLandingEnabled;  // only ever cleared at init: never set on retail, so the hard-landing branch is dead
u8 gZoneLimiterShown;  // the zone-mode limiter message was shown


extern "C" {

// CarElem::ApplyCurve/Torque consumes this actual threshold/rate pair
// as rate * max(0, rpm - threshold). Original name/API boundary unproven.
static inline void SetEngineFalloffRamp(EngineCurve* curve, f32 start, f32 gradient) {
    curve->falloffStart = start;
    curve->falloffRate = gradient;
}

// Builds the engine torque curve from v = {hp, hp rpm, peak torque, torque rpm, redline rpm, idle torque}: a
// parabola through the torque peak and the hp point below it, another from the peak down to 30% at redline.
void BuildEngineTorqueCurve(EngineCurve* curve, const f32* v) {
    curve->falloffStart = v[1];
    curve->drag = 1.3515152f * (v[5]);
    curve->peak = v[3];
    f32 tq = 5252.0f * v[0] / MaxF(v[1], 0.00001f);  // torque at the hp point (names unproven)
    f32 idle;  /* idle and lin declared before top/red (form unproven): they must number above them */
    f32 lin;
    f32 top;
    f32 red;
    f32 r0 = v[3];
    f32 peak = 1.3515152f * v[2];
    f32 hp = 1.3515152f * tq;
    curve->floor = 0.0f;
    f32 d = curve->falloffStart;  /* values built up in place (form unproven): each half is its own object */
    d = d - r0;
    f32 a = (hp - peak) / MaxF(Sq(d), 0.00001f);
    // MATCHING-AID (unproven form): unused -2a establishes the TU float-pool order.
    // GC3.0a5 emits its literal load/multiply at ISEL and removes them before pass 1;
    // the -2.0f pool entry remains before 8000 and 0.3. Natural source origin stays OPEN.
    f32 slope = -2.0f * a;
    // Preserve the ramp threshold while setting its normalized falloff rate.
    SetEngineFalloffRamp(curve, curve->falloffStart, hp / 8000.0f);
    f32 con = a * Sq(r0);
    f32 low = 0.3f * v[2];
    f32 peak2 = 1.3515152f * v[2];
    lin = -2.0f * a;
    lin = lin * r0;
    curve->hiA = a;
    low = 1.3515152f * low;
    idle = curve->drag;
    idle = idle + lin;
    curve->hiC = peak + con;
    curve->hiB = idle;
    top = curve->peak;
    red = v[4];
    d = red - top;
    f32 b = (low - peak2) / MaxF(Sq(d), 0.0001f);
    curve->loA = b;
    curve->loB = curve->drag + -2.0f * b * top;
    curve->loC = peak2 + b * Sq(top);
}
static f32 RpmFromRad(f32 angular_speed) { return angular_speed / (6.2831855f / 60.0f); } /* Helper name unproven */


void BuildTorqueCurveFromConfig(EngineCurve* curve, const CbSetup* cfg, f32 power_scale, f32 torque_rpm_scale, f32 power_rpm_scale) {
    f32 v[6];
    v[0] = cfg->powerMax * power_scale / 746.0f;
    v[2] = cfg->torqueMax * power_scale / (4.45f * 0.305f);
    v[1] = cfg->powerRpm * power_rpm_scale;
    v[3] = cfg->torqueRpm * torque_rpm_scale;
    v[4] = cfg->idleSpeed;
    v[5] = cfg->drag;
    BuildEngineTorqueCurve(curve, v);
}
static f32 SafeInv(f32 x) { return 1.0f / MaxF(x, 0.01f); } /* Helper name unproven */

f32 GetCarBoostStrength(CarBody* car) {
    f32 boost_strength;
    if (car->driveBoostActive) {
        boost_strength = driveTune.v[6];
    } else {
        boost_strength = landingTune.v[6];
    }
    return car->f2D8 * boost_strength;
}

f32 GetCarTopSpeed(CarBody* car) {
    f32 speed_offset;
    if (car->driveBoostActive) {
        speed_offset = driveTune.v[7];
    } else if (gHeatMode) {
        speed_offset = heatTune.v[13];
    } else {
        speed_offset = landingTune.v[7];
    }
    return car->f2D0 + speed_offset;
}

f32 GetLandingAirTimeBoostFactor(void) {
    if (gHeatMode) {
        return heatTune.v[14];
    }
    return landingTune.v[2];
}

f32 GetLandingBoostTime(void) {
    if (gHeatMode) {
        return heatTune.v[15];
    }
    return landingTune.v[3];
}

f32 fn_80181AEC(void) { return driveTune.v[3]; }

extern "C++" int OptE3Demo(void);  // cmdline.cpp (C++ linkage; this part of the file sits in an extern "C" block)
extern "C" {
int GetDifficultyTuningBool(const char* name);                                       // debug switch
}

// Resets the car body tunables (when asked) and registers them with the debug tuner.
void RegisterCarBodyTunables(void) {
    static bool firstTime = true;  // reset the tunables to their defaults
    if (firstTime) {
        landingTune.Reset();
        driveTune.Reset();
        lbl_8055E4E8[0] = 30.0f;
        lbl_8055E4E8[1] = 2.0f;
    }
    AddTuneFloat("Bad landing bounce time", &gBadLandingBounceTime, 0.0f, 5.0f, 0.25f);
    AddTuneFloat("Offroad speed factor", &gOffroadSpeedFactor, 0.1f, 1.0f, 0.1f);
    AddTuneFloat("Water speed factor", &gWaterSpeedFactor, 0.1f, 1.0f, 0.1f);
    int e3 = OptE3Demo();
    f32 burn = 0.4f * (e3 ? 0.625f : 1.0f);
    if (firstTime) {
        heatTune.Reset(burn, e3);
        gAirGravityScale = 1.7f;
    }
    if (GetPhysicsRaceOpts()->type & 0x100000) {
        AddTuneFloat("OK-Landing Min Air-time Required", &landingTune.v[1], 0.0f, 1.5f, 0.1f);
        AddTuneFloat("OK-Landing Max Speed", &landingTune.v[7], 140.0f, 200.0f, 5.0f);
        AddTuneFloat("OK-Landing Boost Strength", &landingTune.v[6], 0.25f, 6.0f, 0.25f);
        AddTuneFloat("OK-Landing Boost Time =", &landingTune.v[3], 0.0f, 4.0f, 0.25f);
        AddTuneFloat("OK-Landing Boost Time += (Air-time X", &landingTune.v[2], 0.0f, 4.0f, 0.25f);
        AddTuneFloat("OK Landing Max Boost Time", &landingTune.v[0], 1.0f, 12.0f, 1.0f);
    }
    if (GetPhysicsRaceOpts()->type & 0x80000) {
        AddTuneFloat("TEMP fade rate (ground)", &heatTune.v[0], 0.0f, 2.0f, 0.05f);
        AddTuneFloat("TEMP fade rate (air)", &heatTune.v[1], 0.0f, 2.0f, 0.05f);
        AddTuneFloat("TEMP burn rate", &heatTune.v[3], 0.0f, 2.0f, 0.05f);
        AddTuneFloat("Boost strength", &heatTune.v[5], 0.25f, 6.0f, 0.25f);
        AddTuneFloat("Overheat time", &heatTune.v[8], 0.0f, 10.0f, 0.25f);
        AddTuneFloat("Overheat braking", &heatTune.v[10], 0.0f, 1.0f, 0.1f);
        AddTuneFloat("Overheat throttle", &heatTune.v[9], 0.0f, 1.0f, 0.1f);
        AddTuneFloat("Overheat target speed", &heatTune.v[11], 0.0f, 180.0f, 5.0f);
        AddTuneFloat("Nonboost slowdown", &heatTune.v[12], 0.0f, 10.0f, 0.25f);
    }
    if (GetDifficultyTuningBool("unlimited_turbo")) {
        heatTune.v[3] = 0.0f;
    } else {
        heatTune.v[3] = burn;
    }
    firstTime = false;
}

void FadePostRaceCarState(CarStateBlock* state) {
    f32 fade_delay = GetRandomFloatInRange(4, 0.6f, 0.85f);
    f32 fade_offset = GetRandomFloatInRange(4, 0.05f, 0.25f);
    f32 state_time = GetCarStateTime(state);
    if (state_time > fade_delay && state_time > fade_offset) {
        FadeCarStateColors(state, state_time - fade_offset);
    }
}

void InitCarBodyModule(void) {
    static bool firstInit = true;
    u32 flags = GetPhysicsRaceOpts()->type;
    gHeatMode = (flags >> 19) & 1;
    gCarBodyCount = 0;
    AllocMassLists(8);
    ResetLooseWheels();
    lbl_8055E4D4 = 1;
    RegisterCarBodyTunables();
    if (firstInit) {
        gTurboTimes.a = 10.0f;
        gTurboTimes.b = 2.0f;
    }
    firstInit = false;
    AddTuneSwitch("Enable Stalling", &gEnableStalling);
    gCarHardLandingEnabled = 0;
    fn_8018C50C();
}

void ShutdownCarBodyModule(void) {
    fn_8018C510();
    ClearLooseWheels();
    FreeMassList();
}

void CreateCarManagers(void) {
    CreateCarElemMgr();
    CreateCarGearMgr();
}

}  // extern "C"

CarBody::CarBody(void) {
    block.hint = -1;
    AddMassListCar();
    gCarBodies[gCarBodyCount++] = this;
}

extern "C" {

// ValVec3C: valvec3.h's ValVec3.
class CbValueNode {
public:
    virtual const char* GetName(void);
    virtual int Has(const char* key);
    virtual int GetPair(int index, const char** key, const char** value);
    virtual const char* GetValue(const char* key);
    virtual const char* GetString(const char* key, const char* def);
    virtual s32 GetIntValue(const char* key);
    virtual s32 GetInt(const char* key, s32 def);
    virtual f32 GetFloat(const char* key);
    virtual f32 GetFloat(const char* key, f32 def);
    virtual s32 GetBoolValue(const char* key);
    virtual int GetBool(const char* key, int def);
    virtual ValVec3 GetVec3(const char* key);
    virtual ValVec3 GetVec3Or(const char* key, ValVec3 def);
    virtual void v3C(void);
    virtual void v40(void);
    virtual void v44(void);
    virtual void v48(void);
    virtual void v4C(void);
    virtual void v50(void);
    virtual s32 GetEnum(const char* key, const char* def);  // 0x54
};

class CbValueTable {
public:
    virtual CbValueNode* FindChild(const char* name);  // 0x8
};

CbValueTable* LoadValueTable(const char* name);
void FreeValueTable(CbValueTable* table);
CarLayout* GetCarLayout(const char* car);  // carlayout.cpp
CarStateBlock* FindVehicleBlockById(s32);
void LoadCarChassisParams(CbSetup* setup, CbValueTable* table);
void* FindOrAddTweakMultiplier(const char* model);
void ApplyTweakMultipliers(CbSetup* setup, void* tune);
void ApplyDamageFactor(s32 car, void* look);
u8* InitDeityCarSlot(s32 car_index, CarBody* body);
void RegisterRaceCar(CarBody* race_car, s32 car);
void ApplyCarSetupToPhysics(s32 car, u8* setup);
void GetMassListCx(s32 car, u8** out);
void fn_801836DC(CarBody* p, CarDesc* desc);
void InitializeCarDamage(CarBody* car, CarDesc* desc);
void LoadCarBodyMesh(CarBody* car, const CarDesc* cfg);
u8* CreateEngineSound(CarBody* p);
u8* CreateTireSound(CarBody* p);
u8* CreateCarSound(CarBody* p);
void NotifyCarInit(s32 car);
int GetDifficultyTuningBool(const char* name);
void BuildCarBodyCollision(CarBody* car, CarDesc* desc);
}  // extern "C"
struct PlayerLook;
struct BodyDesc;
void GetPlayerLook(PlayerLook* look, s32 vehicle);
extern "C" {

// CarBody::Init: copies the descriptor's identity and setup blocks, reads the chassis tuning from
// "<model>.car/physics.val" (camera, head positions in inches, suspension, speed limiter, gravity boosts),
// sets up the rigid body, wheels, collision shapes and sub-systems, then resets the body.
/* Real member body (2026-11-23): the descriptor parameter is used directly, `this` until the chassis node is found, the
   byte view p after it (numfit: p is numbered after table/chassis), and the name string as (char*)this + 0x234 at each use.
   The CarDesc view cd of the descriptor is passed to the four (p, desc) calls: those argument moves keep cd's copy alive into
   scheduling pass 1 as a user of d's entry copy, so d's copy (mr r28,r4) is scheduled before this's (mr r27,r3). */
/* Helper name unproven (interlude has the same one for ValueNode) */
static inline s32 GetEnumOr(CbValueNode* node, const char* key, const char* names, s32 def) {
    return node->Has(key) ? node->GetEnum(key, names) : def;
}
}  // extern "C"

void CarBody::Init(BodyDesc* d) {
    CarDesc* cd = (CarDesc*)d;
    char path[0x50];
    CbSetup setup;
    f2680 = 0;
    model = cd->model;
    f5A4 = cd->fE8;
    model_flags = cd->ident.model_flags;
    if (model_flags == 0) {
        model_flags = 0x0FF807FF;
    }
    if (GetPhysicsRaceOpts()->type & 0x400) {
        model_flags |= 0x80000000;
    }
    index = cd->index;
    car_type = cd->car_type;
    ident = cd->ident;
    layout = GetCarLayout(ident.model);
    s32 id = ident.vehicle;
    block = cd->block;
    state_block = FindVehicleBlockById(id);
    if (!AreRivalsEnabled()) {
        state_block = 0;
    }
    SafeSprintf(path, 0x50, "%s.car/physics.val", ident.model);
    CbValueTable* table = LoadValueTable(path);
    CbValueNode* chassis = table->FindChild("Chassis");
    chase_camera_dist = chassis->GetFloat("chase_camera_dist", 0.0f);
    chase_camera_height = chassis->GetFloat("chase_camera_height", 0.0f);
    const ValVec3& head = chassis->GetVec3("head_pos");
    head_pos_x = head.x;
    head_pos_y = head.y;
    head_pos_z = head.z;
    lookback_head_pos_x = head_pos_x;
    lookback_head_pos_x *= 0.2f;
    lookback_head_pos_y = head_pos_y;
    lookback_head_pos_y += 3.0f;
    lookback_head_pos_z = head_pos_z;
    const ValVec3& back = chassis->GetVec3Or("lookback_head_pos", *(ValV3*)&lookback_head_pos_x);
    lookback_head_pos_x = back.x;
    lookback_head_pos_y = back.y;
    lookback_head_pos_z = back.z;
    head_pos_x *= 0.0254f;
    head_pos_y *= 0.0254f;
    head_pos_z *= 0.0254f;
    lookback_head_pos_x *= 0.0254f;
    lookback_head_pos_y *= 0.0254f;
    lookback_head_pos_z *= 0.0254f;
    head_pitch = 0.0174f * chassis->GetFloat("head_pitch");
    const char* treeClasses = "light\0medium\0heavy\0\0";
    treehit_class = GetEnumOr(chassis, "treehit_class", treeClasses, 1);
    GetPlayerLook((PlayerLook*)(pad2C4), ident.vehicle);
    ApplyDamageFactor(cd->index, pad2C4);
    f25C0 = (FindVehicle(ident.vehicle)->flags >> 2) & 1;
    LoadCarChassisParams(&setup, table);
    ApplyTweakMultipliers(&setup, FindOrAddTweakMultiplier(ident.model));
    setup.mass = setup.mass * mass_factor;
    setup.grip = setup.grip * (0.5f * (f2F4 + f2F8));
    setup.slip = setup.slip * tire_slip_factor;
    for (s32 i = 0; i < 4; i++) {
        CbValueNode* axle = table->FindChild((i == 0 || i == 1) ? "Front" : "Rear");
        wheels[i].radius = cd->wheel[i];
        wheels[i].v40 = In(axle->GetFloat("max_compression", 8.0f)) - wheels[i].radius;
        setup.wheels[i].radius = wheels[i].radius;
    }
    cd->mass = setup.mass / 0.4545f;
    cd->ix = setup.mx / (0.4545f * 0.305f * 0.305f);
    cd->iy = setup.my / (0.4545f * 0.305f * 0.305f);
    cd->iz = setup.mz / (0.4545f * 0.305f * 0.305f);
    RigidBody::Init(d);
    ((u8*&)src) = InitDeityCarSlot(index, this);
    RegisterRaceCar(this, index);
    suspension_y_offset = -In(chassis->GetFloat("susp_y", 0.0f));
    wheel_lock = setup.wheelLock;
    speed_limit = Mph(1000.0f);
    if (GetPhysicsRaceOpts()->type != kEventZone) {
        speed_limit = Mph(speed_limiter_offset + chassis->GetFloat("speed_limiter", speed_limit));
    } else if (!gZoneLimiterShown) {
        gZoneLimiterShown = 1;
        DebugPrint("%s", "CAR: Disabling speed limiter in zone mode.");
    }
    gravity_boost = chassis->GetFloat("gravity_boost", 0.0f);
    down_gravity_boost = chassis->GetFloat("down_gravity_boost", gravity_boost);
    squishy = chassis->GetBool("squishy", 0);
    offset.x = setup.modelOffset.x;
    offset.y = setup.modelOffset.y;
    offset.z = setup.modelOffset.z;
    CollVolume::PostUpdate();
    if (type == 'ACAR') {
        setup.torqueBalance = 0.75f;
    }
    setupA = setup;
    setupB = setupA;
    ApplyCarSetupToPhysics(index, (u8*)&setupA);
    f32 (*points)[4] = 0;
    GetMassListCx(index, (u8**)&points);
    for (int w = 0; w < 4; w++) {
        RVec3* d = (RVec3*)wheels[w].local;
        d->Set(points[w][0], points[w][1], points[w][2]);
    }
    fn_801836DC(this, cd);
    BuildCarBodyCollision(this, cd);
    InitializeCarDamage(this, cd);
    LoadCarBodyMesh(this, cd);
    bool player = cd->kind == 'PCAR';
    engineSound = CreateEngineSound(this);
    if (player) {
        tireSound = CreateTireSound(this);
    } else {
        tireSound = 0;
    }
    car_sound = CreateCarSound(this);
    NotifyCarInit(index);
    FreeValueTable(table);
    u8 trees = 0;
    if (player && GetDifficultyTuningBool("player_destroys_trees")) {
        trees = 1;
    }
    f25C8 = trees;
    if (GetPhysicsRaceOpts()->type == kEventCrush) {
        f25C8 = 1;
    }
    ResetCarBody(this);
}

struct Joint;

extern "C" {

Corner* AllocateCornerFromPool(void);
Joint* CreateJoint(int model, const char* name, int flags);
ValVec3* GetJointBaseOrigin(Joint* joint);
void FreeJoint(Joint* joint);
}  // extern "C"
void* operator new(unsigned long n, const char* tag);
extern "C" {


// A point in body space, made relative to the centre of mass.
static inline RVec3 BodyPoint(const CarBody* car, f32 x, f32 y, f32 z) {
    RVec3 at(x, y, z);
    RVec3 r;
    r.x = at.x - car->offset.x;
    r.y = at.y - car->offset.y;
    r.z = at.z - car->offset.z;
    return r;
}

// Builds the body's collision: two wheel contact corners at the "wheel" joint, then a group of twelve spheres
// sized from the model's bounding box (front, middle and rear rows) and a box around the whole body.
void BuildCarBodyCollision(CarBody* car, CarDesc* desc) {
    f32 minX = 0.0f;
    f32 maxX = 0.0f;
    f32 minY = 0.0f;
    f32 maxY = 0.0f;
    f32 minZ = 0.0f;
    f32 maxZ = 0.0f;
    f32 stiff;
    f32 damp;
    stiff = 50000.0f;
    f32 mass = 4938240000.0f;
    f32 invMass = 0.5f / mass;
    damp = 0.3f;
    GetModelBounds(car->model, &minX, &maxX, &minY, &maxY, &minZ, &maxZ);
    Joint* wheel = CreateJoint(car->model, "wheel", -1);
    if (wheel) {
        ValVec3* wheel_origin = GetJointBaseOrigin(wheel);
        AddBodyCorner(car, RVec3(wheel_origin->x, maxY + car->offset.y + In(4.0f), wheel_origin->z), 2.0f * stiff);
        AddBodyCorner(car, RVec3(-wheel_origin->x, maxY + car->offset.y + In(4.0f), wheel_origin->z), 2.0f * stiff);
        FreeJoint(wheel);
    }
    minY = MaxF(minY, 0.2f);
    RVec3 model_offset = car->offset;
    minX += model_offset.x;
    maxX += model_offset.x;
    minY += model_offset.y;
    maxY += model_offset.y;
    minZ += model_offset.z;
    maxZ += model_offset.z;
    if (car->car_type == 84 && !(GetPhysicsRaceOpts()->type & 0x1000)) {
        maxZ -= In(30.0f);
    }
    car->f5BC = maxZ;
    CollShape* shape = new ("car-volume") SphereGroup(&car->mtx, car);
    car->body_shape = shape;
    f32 zRear = maxZ - 0.45000002f;
    f32 yMid = 0.45000002f + minY;
    f32 a = maxX - 0.45000002f;
    f32 b = 0.8f * a;
    f32 yRear = 0.36f + minY;
    f32 h = 0.5f * (maxY - minY);
    f32 zMid = 0.5f * (minZ + maxZ);
    f32 zRearMid = 0.5f * (zRear + zMid);
    f32 ySide = minY + h;
    RVec3 rear(0.7f, 0.1f, 1.0f);
    RVec3 mid(0.7f, 0.1f, 1.0f);
    f32 xSide = maxX - h;
    f32 zFront = 0.44999998f + minZ;
    f32 yFront = 0.44999998f + minY;
    f32 xFront = maxX - 0.44999998f;
    f32 zFrontMid = 0.5f * (zFront + zMid);
    RVec3 front(0.7f, 0.1f, 1.0f);
    AddSpherePart(car->body_shape, BodyPoint(car, -b, In(10.0f) + yRear, zRear), mid, 0.36f, stiff, damp, mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, 0.0f, In(10.0f) + yRear, zRear), mid, 0.36f, stiff, damp, mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, b, In(10.0f) + yRear, zRear), mid, 0.36f, stiff, damp, mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, -a, In(10.0f) + yMid, zRearMid), mid, 0.45000002f, stiff, damp, mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, a, In(10.0f) + yMid, zRearMid), mid, 0.45000002f, stiff, damp, mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, 0.8f * -xSide, In(10.0f) + ySide, zMid), rear, h, stiff, damp, mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, 0.8f * xSide, In(10.0f) + ySide, zMid), rear, h, stiff, damp, mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, -xFront, In(10.0f) + yFront, zFrontMid), front, 0.44999998f, stiff, damp, mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, xFront, In(10.0f) + yFront, zFrontMid), front, 0.44999998f, stiff, damp, mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, -xFront, In(10.0f) + yFront, zFront), front, 0.44999998f, stiff, damp, mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, 0.0f, In(10.0f) + yFront, zFront), front, 0.44999998f, stiff, damp, mass, invMass);
    AddSpherePart(car->body_shape, BodyPoint(car, xFront, In(10.0f) + yFront, zFront), front, 0.44999998f, stiff, damp, mass, invMass);
    RVec3 center(0.5f * (maxX + minX), 0.5f * (maxY + minY), 0.5f * (maxZ + minZ));
    CollShape* box = new ("car_box") OrientedBoxShape(&car->mtx, center, car, 5.0f * stiff, damp, 0.5f * (maxX - minX), 0.5f * (maxY - minY),
                          0.5f * (maxZ - minZ));
    SetSphereGroupBox(car->body_shape, box);
    car->AddShape(car->body_shape);
    car->b1E8 = 1;
    car->body_shape->SetSurface(0x6D);
    if (car->type == 'PCAR') {
        car->body_shape->vf44(1);
    } else {
        car->body_shape->vf44(6);
    }
}

void fn_801836DC(CarBody* p, CarDesc* desc) {}

}  // extern "C"


struct CVec4 {
    CVec4(void) {}
    CVec4(f32 x_, f32 y_, f32 z_, f32 w_) {
        x = x_;
        y = y_;
        z = z_;
        w = w_;
    }
    CVec4(const CVec4& o) { Set(o.x, o.y, o.z, o.w); }
    // Arguments evaluate right to left: the copy reads w first and stores x first.
    void Set(f32 x_, f32 y_, f32 z_, f32 w_) {
        x = x_;
        y = y_;
        z = z_;
        w = w_;
    }
    f32 x, y, z, w;
};


// A sub-object owned by the body, destroyed through its virtual destructor.
class CbPart {
public:
    virtual ~CbPart(void);
    virtual void Update(int impaired);  // 0x0C
};

// The tyre sound at 0x2580, updated every frame.
class CbFx {
public:
    virtual ~CbFx(void);
    virtual void Update(void);  // 0x0C
};

extern "C" void NotifyCarDestroyed(s32 car);
extern "C" void DecrementLayoutReference(u8* p);
extern "C" void FreeCarFlappingParts(CarBody* car);

CarBody::~CarBody(void) {
    NotifyCarDestroyed(index);
    if ((CbPart*)this->engineSound) {
        delete (CbPart*)this->engineSound;
    }
    if ((CbPart*)this->tireSound) {
        delete (CbPart*)this->tireSound;
    }
    delete (CarSoundBase*)this->car_sound;
    FreeCarFlappingParts(this);
    DecrementLayoutReference(((u8*&)this->layout));
    gCarBodyCount--;
}

void CarBody::Reset(void) {
    *(CbPose*)&mtx = *(CbPose*)&block;
    Transform();
    RigidBody::Reset();
    ResetCarBody(this);
}


extern "C" {
void SetCarBodyScale(CarBody* car, f32 scale);
void SetCarLink(CarBody* car, u32 v);
DeityCar* GetDeityCar(int id);
void InitCarStart(CbDescBlock* pose, s32 car, s32 player);
void ClearCarStuck(CarBody* car);
void ApplyCarSetupToPhysics(s32 id, u8* mass);
void RestoreDamageState(CarBody* car, const CarState* q);
s32* GetWeatherDef(void);
void StartCarWipers(CarBody* car);

// Puts the body back to its start state: clears the suspension/sway/damage state, the joints and the
// wheels, re-places the car on its start pose and reapplies the tuned setup.
void ResetCarBody(CarBody* car) {
    car->scale = 0.0f;
    SetCarBodyScale(car, 1.0f);
    car->f5EC = 0.0f;
    car->air_gravity_blend = 1.0f;
    car->squish_offset.x = 0.0f;
    car->squish_offset.y = 0.0f;
    car->squish_offset.z = 0.0f;
    car->squish_velocity.x = 0.0f;
    car->squish_velocity.y = 0.0f;
    car->squish_velocity.z = 0.0f;
    car->f26FC = 0.0f;
    ClearCarStuck(car);
    car->nAdded = car->nSub;
    SetCarLink(car, 0);
    car->f25E8 = 0.0f;
    car->forwardSpeed = 0.0f;
    car->speed = 0.0f;
    car->engineRpm = 0.0f;
    car->f25CC = 0.0f;
    car->handbrake_input = 0.0f;
    car->brake_input = 0.0f;
    car->throttleInput = 0.0f;
    car->steerInput = 0.0f;
    car->f25E8 = 1.0f;
    car->drive_brake = 0.0f;
    car->drive_throttle = 0.0f;
    car->steerAmount = 0.0f;
    car->f25FC = 0.0f;
    car->rollInput = 0.0f;
    car->pitchInput = 0.0f;
    car->smoothed_throttle = 0.0f;
    car->look_back = 0;
    car->boostHeld = 0;
    car->throttle_pressed = 0;
    car->f2614 = 0.0f;
    car->airTime = 0.0f;
    car->f2594 = 0.0f;
    car->boostHeldTime = 0.0f;
    car->air_speed = 0.0f;
    car->overheatTime = 0.0f;
    car->bad_landing_bounce_time = 0.0f;
    car->boostTime = -5.0f;
    car->usingBoost = 0;
    car->driveBoostActive = 0;
    car->turboTimeLeft = 0.0f;
    car->timeInWater = 0.0f;
    car->engineHeat = 0.0f;
    car->ground_normal.x = 0.0f;
    car->ground_normal.y = 1.0f;
    car->ground_normal.z = 0.0f;
    car->airborne = 0;
    car->sway_velocity_x = 0.0f;
    car->sway_velocity_y = 0.0f;
    car->sway_velocity_z = 0.0f;
    car->sway_angle_x = 0.0f;
    car->sway_angle_y = 0.0f;
    car->sway_angle_z = 0.0f;
    car->sway_accel_x = 0.0f;
    car->sway_accel_y = 0.0f;
    car->sway_accel_z = 0.0f;
    car->ilpos = 0;
    car->steerYawDamping = 0;
    car->f2688 = 0.0f;
    car->damage_state = 0;
    car->damage = 0.0f;
    car->display_damage = 0.0f;
    car->f2698 = 0.0f;
    car->damage_display_delay = 0.0f;
    car->stuckTime = 0.0f;
    memset(&car->crash_time, 0, 8);
    car->f2648 = 0;
    car->f2624 = 0;
    car->f2625 = 0;
    car->f263C = 0;
    car->f2638 = 0;
    car->f2628 = 0.0f;
    car->f262C = 0.0f;
    car->f2630 = 0.0f;
    car->f2634 = 0.0f;
    car->f2644 = 0;
    car->f2640 = 0;
    car->stallTime = 0.0f;
    car->f2650 = 0.0f;
    car->stuck = 0;
    SetMassListFlag(car->index, 0);
    car->damaged_wheel = -1;
    car->push.x = 0.0f;
    car->push.y = 0.0f;
    car->push.z = 0.0f;
    ApplyCarSetupToPhysics(car->index, (u8*)&car->setupA);
    for (int i = 0; i < 162; i++) {
        memset(&car->goal[i], 0, sizeof(RVec3));
        car->goal[i].x = 0.0f;
        car->goal[i].y = 0.0f;
        car->goal[i].z = 0.0f;
        car->ease[i].x = 0.0f;
        car->ease[i].y = 0.0f;
        car->ease[i].z = 0.0f;
    }
    CbJoint* j = car->joints;
    for (int i = 0; i < 18; i++, j++) {
        j->spin = 0.0f;
        j->angle = 0.0f;
        j->state = 0;
        j->valid = 0;
        f32 (*q)[4] = (f32 (*)[4])&j->cur;  // both frames as six identity rows
        for (int k = 0; k < 6; k++) {
            q[k][0] = 1.0f;
            q[k][1] = 0.0f;
            q[k][2] = 0.0f;
            q[k][3] = 0.0f;
        }
    }
    car->broken_parts = 0;
    car->f1E40 = 0;
    CbWheel* w = car->wheels;
    for (int i = 0; i < 4; i++, w++) {
        w->spin = 0.0f;
        w->loadN = 0.0f;
        w->load = 0.0f;
        w->v18 = 0.0f;
        w->steer = 0.0f;
        w->v10 = 0.0f;
        w->prevSlip = 0.0f;
        w->slip = 0.0f;
        w->grounded = 0;
        w->contact[0] = 0.0f;
        w->contact[1] = 0.0f;
        w->contact[2] = 0.0f;
        w->local[0] = 0.0f;
        w->local[1] = 0.0f;
        w->local[2] = 0.0f;
        w->plane.nRight = 0.0f;
        w->plane.nFwd = 0.0f;
        w->plane.ground[0] = 0.0f;
        w->plane.ground[1] = 0.0f;
        w->plane.ground[2] = 0.0f;
        w->normal[0] = 0.0f;
        w->normal[1] = 1.0f;
        w->normal[2] = 0.0f;
        w->groundH = 0;
        w->comp = 0.0f;
        w->sound = 0;
        w->flags = 0;
    }
    IdealFollower* f = GetDeityCar(car->index)->Ideal();
    f->il.mode = 0;
    InitCarStart(&car->block, car->index, car->car_type);
    car->SetState((BodyState*)&car->block);
    f->ClearFlag();
    RestoreDamageState(car, !IsReplayPlaying() ? &car->state : &car->saved);
    car->body_shape->Reset();
    if (*GetWeatherDef() == 1) {
        StartCarWipers(car);
    }
    car->f26CC = 1.0f;
    car->f26D0 = 1.0f;
    car->placement_serial = 0;
    car->f26D8 = -1000.0f;
    car->last_hit_time = -1000.0f;
    car->air_gravity = 9.81f;
    ((CarSoundBase*)car->car_sound)->Reset();
}

}  // extern "C"

void CarBody::PostRace(void) {
    if (state_block) {
        SaveDamageState(this, &state);
        StoreCarState(state_block, &state);
        if (GetPostRaceMode() == 2 && type != 'PCAR' && !(ident.b6C & 4)) {
            FadePostRaceCarState(state_block);
            CopyCarStateBlock(state_block, &state);
        }
    }
}


// The physics solver's per-body records (masslist.cpp names them MassSet/ContactSet/CrossSet/CxEntry).
/* Helper name unproven */ struct CbSolPlain {
    FloatVal W(void) const { return FloatVal(w); }
    f32 x, y, z, w;
};
struct CbSolVec : CbSolPlain {
    CbSolVec(void) {}
};
struct CbSolMass {
    CbSolVec pos;     // offset 0x0
    CbSolVec rot[3];  // offset 0x10 (rows)
    CbSolVec quat;    // offset 0x40
    CbSolVec vel;     // offset 0x50
    CbSolVec avel;    // offset 0x60
    u8 pad70[0x20];
    CbSolVec force;   // offset 0x90
    CbSolVec torque;  // offset 0xA0
};
struct CbSolContact {
    CbSolVec v0;        // offset 0x0
    CbSolVec v10;       // offset 0x10
    CbSolVec v20;       // offset 0x20
    CbSolVec v30;       // offset 0x30
    CbSolVec pts[13];   // offset 0x40
    CbSolVec nrm[4];   // offset 0x110
    CbSolVec ref[4];   // offset 0x150
    CbSolVec v190;      // offset 0x190
    CbSolVec v1A0;      // offset 0x1A0
    u8 pad1B0[0x40];
};
struct CbSolCross {
    CbSolVec pts[7];    // offset 0x0, body-space wheel points
    CbSolVec v70;       // offset 0x70
    CbSolVec v80;       // offset 0x80
    CbSolVec v90;       // offset 0x90
    CbSolVec vA0;       // offset 0xA0
    CbSolVec vB0;       // offset 0xB0
    u8 padC0[0x60];
    CbSolVec v120;      // offset 0x120
    CbSolVec v130;      // offset 0x130
    CbSolVec v140;      // offset 0x140
    CbSolVec v150;      // offset 0x150
    u8 pad160[0x30];
};
struct CbSolCx {
    s16 id;             // offset 0x0
    u8 pad2[0x2];
    s32 surface[4];     // offset 0x4, per wheel
};

#include "game/surftype.h"

class CbFlagsV {
public:
    virtual ~CbFlagsV(void);  // 0x08 (the car's Controller (0x270C, Hybrid/IDriver): slot 0 is its destructor)
    virtual void v0C(void);
    virtual void v10(void);
    virtual u32 Flags(void);  // 0x14
};

class CbStepV {
public:
    virtual void v08(void);
    virtual void Step(void);  // 0xC
};

static inline CbSolVec CbSolVec4(f32 x, f32 y, f32 z) {
    CbSolVec v;
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}

static inline CbSolVec CbSolVec4(f32 x, f32 y, f32 z, f32 w) {
    CbSolVec v;
    v.x = x;
    v.y = y;
    v.z = z;
    v.w = w;
    return v;
}

// CbV3: rvec.h's RVec3.
// The game-side 4-vector: built from a solver record through its xyz and w, written back through a temporary.
// Names unproven (CbVec4, Set, Sol, CbFrame); the shapes come from the target copies.

/* Helper name unproven: RVec3 built with reference lanes */
struct CbV3R : RVec3 {
    CbV3R(const f32& a, f32 b, f32 c) {
        x = a;
        y = b;
        z = c;
    }
};

struct CbVec4 {
    CbVec4(void) {}
    CbVec4(f32 x_, f32 y_, f32 z_, f32 w_) {
        x = x_;
        y = y_;
        z = z_;
        w = w_;
    }
    CbVec4& operator=(CbSolPlain s) {
        SetWP(s.W(), CbV3R(s.x, s.y, s.z));
        return *this;
    }
    CbVec4(CbSolPlain s) {
        SetWP(s.W(), CbV3R(s.x, s.y, s.z));
    }
    /* Helper name unproven: Set with the lane first (retail's copy-before-temp slot order) */
    void SetWP(FloatVal w_, const RVec3& p) {
        x = p.x;
        y = p.y;
        z = p.z;
        w = w_;
    }
    CbSolVec Sol(void) const { return CbSolVec4(x, y, z, w); }
    f32& operator[](int i) { return (&x)[i]; }
    f32 x, y, z, w;
};

extern "C" {
void UpdatePlayerCarControls(void);
void UpdateAiDriversHook(void);  // updates every AI driver
void UpdateInterludeAiOrders(void);
void GetMassListArrays(CbSolMass** m, CbSolContact** c, CbSolCross** x, CbSolCx** cx, s32* n);
void PostUpdateAllCars(void);
void fn_801BF1B4(void);
SurfType* GetSurfType(int i);
int GetGroundSurfaceType(const f32* p);
int fn_802B02C8(const RVec3* p);
void UpdateHingedParts(CarBody* car);
s32 GetCarGear(CarBody* body);
extern CarElem* gCarElems;  // carelem.cpp: one per car
}

static inline void AddScaled(f32* f, const ValVec3* dir, f32 k) {
    f[0] = f[0] + dir->x * k;
    f[1] = f[1] + dir->y * k;
    f[2] = f[2] + dir->z * k;
}

struct CbEvent {
    s32 id;
    f32 a;
    f32 b;
    s32 c;
};

struct CbLeanEvent {
    s32 id;
    f32 lean;
    u8 dive;  // retail stores a byte (stb); the event stays 12 bytes
};

struct CbSpinEvent {
    s32 id;
    bool left;  // retail stores the compare result unmasked (srwi + stb)
};

static inline void ObRotateRows(RVec3* out, const f32* m, const f32* v) {
    if ((const f32*)out == v) {
        f32 x = Dot3(v[0], m[0], v[1], m[3], v[2], m[6]);
        f32 y = Dot3(v[0], m[1], v[1], m[4], v[2], m[7]);
        f32 z = Dot3(v[0], m[2], v[1], m[5], v[2], m[8]);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(v[0], m[0], v[1], m[3], v[2], m[6]);
        out->y = Dot3(v[0], m[1], v[1], m[4], v[2], m[7]);
        out->z = Dot3(v[0], m[2], v[1], m[5], v[2], m[8]);
    }
}


extern "C" {
void GetCarContactSet(s32 id, CbSolContact** c);
f32 GetLandingAirTimeBoostFactor(void);
f32 GetLandingBoostTime(void);
void AwardBetaCar(s32 id, int kind, f32 v);
int HasCarReachedJumpAirTime(CarBody* car);
int IsCarInBoostArea(s32 id);
f32 GetTerrainMorphSpeedAt(void* q, f32 x, f32 z);  // heightfld; retail passes p + 0x6C first
extern s32 gPhysicsFrame;
int GetBetaMeterTotal(s32 id);
f32 GetCarRumbleLevel(s32 id);
void SetCarRumbleLevel(s32 car_index, f32 rumble);
void CrashCar(CarBody* car);
f32 fn_801DCEC0(s16 id, f32 x, f32 z);  // heightfld.cpp defines it with the same parameters (unused)
}

extern "C" {

/* Helper name unproven: an upward impulse at the centre of mass */
static inline void KickUp(CarBody* car, f32 k) {
    f32 up = 10.0f * k;
    car->AddImpulse(1.0f, RVec3(0.0f, up, 0.0f), car->mtx.pos);
}
/* Helper name unproven: a vertical force at the centre of mass */
static inline void LiftUp(CarBody* car, f32 k) {
    car->AddForceAt(RVec3(0.0f, k, 0.0f), car->mtx.pos);
}
static inline bool CarHot(CarBody* car) { return car->boostTime > 0.001f; }
static inline bool CarOnGas(CarBody* car) { return car->throttleInput > 0.5f; }
/* Helper name unproven: the roll torque gain (speed ramp times the mass torque) */
// PROVISIONAL: named roll-blend factor ownership is unproven.
// PROVISIONAL: clock query name and temporary-reference ownership are unproven.
static inline f32 PhysicsTime() { return gPhysicsTime; }

// Roll control feeds both airborne attitude and the body sway response.
static inline f32 BodyRollInput(CarBody* car) { return car->rollInput; }
// Inline boundary supported by MWCC register allocation: single-value wantP window 435.5..437.5;
// six distinct helper-free bodies miss 76/78/84/104/160/758 rows (distinct raw words and call sites).
// Original helper structure and name unconfirmed.
static inline f32 DesiredNose(f32 pitch, f32 nose) { return 0.25f * pitch - nose; }
/* Helper name unproven: the car's right axis, the first row of its matrix. */
static inline const Vec* RightOf(CarBody* car) {
    const RMtx* m = &car->mtx;
    return &m->rot.x;
}

// Before a physics step: copy the solver's wheel ground points/normals in, run the timers (stun, wheelie, air,
// boost, heat, spin), apply the self-righting, stunt, landing, ramp, water, slope and steering forces/torques,
// track boost/overheat state and tricks (flips and spins counted while airborne), and drive the sound/FX hooks.
void PreStepCarBody(CarBody* car) {
    CbSolContact* sol;
    if (IsLoadingActive()) {
        car->steerInput = 0.0f;
        car->throttleInput = 0.0f;
        car->brake_input = 1.0f;
        car->boostHeld = 0;
    }
    if (car->f25C0) {
        car->turboTimeLeft = gTurboTimes.a;
    }
    GetCarContactSet(car->index, &sol);
    for (int i = 0; i < 4; i++) {
        CbWheel* w = &car->wheels[i];
        const CbSolVec& g = sol->ref[i];
        ((RVec3*)w->plane.ground)->Set(g.x, g.y, g.z);
        const CbSolVec& n = sol->nrm[i];
        ((RVec3*)w->normal)->Set(n.x, n.y, n.z);
    }
    if (car->boostHeld) {
        car->boostHeldTime += 0.016683351f;
    } else {
        car->boostHeldTime = 0.0f;
    }
    car->f2650 = MaxF(0.0f, car->f2650 - 0.016683351f);
    if (!NearZero(car->f2650)) {
        if (car->speed < Mph(20.0f)) {
            car->f2650 = MinF(car->f2650, 0.5f);
        }
        f32 roll;
        if (car->airborne > 2 && (roll = PSVECDotProduct(&car->avel, &car->mtx.rot.y), (f32)__fabs(roll) < 2.0f)) {
            f32 a = Lerp(0.0f, 1.0f, Ramp(car->f2650, 0.0f, 1.0f));
            f32 m = car->Mass();
            f32 gain = Lerp(0.0f, 1.0f, Clamp01(InvLerp(Mph(10.0f), Mph(30.0f), car->speed)));
            f32 k = gain * (m * 100.0f * 9.81f * 0.305f * a);
            RVec3 t;
            t.x = car->mtx.rot.y.x * (roll > 0.0f ? k : -k);
            t.y = car->mtx.rot.y.y * (roll > 0.0f ? k : -k);
            t.z = car->mtx.rot.y.z * (roll > 0.0f ? k : -k);
            car->AddTorque(t);
        }
    }
    if (car->boostTime > 0.01f || car->usingBoost) {
        CbEvent ev;
        ev.id = car->index;
        ev.a = 1.0f;
        ev.b = car->engineRpm;
        ev.c = -1;
        AppendPhysMsg(4, &ev, sizeof(ev));
    }
    if (car->smoothed_throttle - car->throttleInput > 0.2f) {
        car->smoothed_throttle = 0.0f;
        if (RandomInt(4, 10) < 3) {
            ((CarSoundBase*)car->car_sound)->vf1C();
            CbEvent ev;
            ev.id = car->index;
            ev.a = 1.0f;
            ev.b = car->engineRpm;
            ev.c = -1;
            AppendPhysMsg(4, &ev, sizeof(ev));
        }
    }
    car->smoothed_throttle = Lerp(car->throttleInput, car->smoothed_throttle, 0.99f);
    f32 airLift = 0.0f;
    int still;
    if (!(GetPhysicsRaceOpts()->type & 0x4000)) {
        still = NearZero(car->damage);
    } else {
        still = !(NearZero(car->damage - 1.0f));
    }
    if (!NearZero(car->f2650)) {
        still = 0;
    }
    if (still && (car->type != 'PCAR' || car->src->v14())) {
        if (car->airborne <= 2 && car->mtx.rot.y.y < 0.35f) {
            if (car->airborne == 0 || !(FAbs(car->f2614) <= __float_epsilon[0]) || car->mtx.rot.y.y < 0.0f) {
                f32 t = CbAdd(car->f2614, 0.016683351f);
                car->f2614 = t;
                f32 speed = car->speed;
                if (speed < 8.0f) {
                    car->f2614 = CbAdd(t, 1.5f * 0.016683351f);
                }
            } else {
                car->f2614 = 0.0f;
            }
        } else {
            car->f2614 = 0.0f;
        }
        if (!(car->f2614 < 3.0f)) {
            if (car->mtx.rot.y.y > 0.5f) {
                car->f2614 = 0.0f;
            } else if (!(FAbs(car->mtx.rot.z.y) > 0.5f)) {
                f32 side = -car->mtx.rot.x.y;
                if ((f32)__fabs(-car->mtx.rot.x.y) < 0.01f) {
                    side = 0.1f;
                }
                RVec3 axis;
                axis.x = car->mtx.rot.z.x * side;
                axis.y = car->mtx.rot.z.y * side;
                axis.z = car->mtx.rot.z.z * side;
                f32 m = car->mass;
                f32 k = m * 9.81f * 30.0f * 0.305f;
                RVec3 t;
                t.x = axis.x * k;
                t.y = axis.y * k;
                t.z = axis.z * k;
                f32 spin = 5.0f * (PSVECDotProduct(&car->avel, &axis) - 1.5f);
                f32 damp = 1.0f - Clamp01(spin);
                t.x = t.x * damp;
                t.y = t.y * damp;
                t.z = t.z * damp;
                car->AddTorque(t);
            }
        }
    }
    if (car->airborne == 0) {
        car->f2648 = 7;
    } else if (car->airborne >= 3) {
        car->f2648 = 0;
        car->f2624 = 0;
        car->f2625 = 0;
    } else if (car->f2648 == 0 && car->airborne < 3) {
        car->f2648 = 1;
    }
    if (car->f2648 >= 1 && car->f2648 <= 6) {
        RVec3 t;
        ScaleTo(&t.x, &car->avel.x, -10000.0f);
        if (NearZero(car->f2650)) {
            car->AddTorque(t);
        }
        car->f2648 = car->f2648 + 1;
    }
    RVec3 a;
    RVec3 b;
    RVec3 up;
    a.x = car->wheels[0].plane.ground[0] - car->wheels[3].plane.ground[0];
    a.y = car->wheels[0].plane.ground[1] - car->wheels[3].plane.ground[1];
    a.z = car->wheels[0].plane.ground[2] - car->wheels[3].plane.ground[2];
    b.x = car->wheels[1].plane.ground[0] - car->wheels[2].plane.ground[0];
    b.y = car->wheels[1].plane.ground[1] - car->wheels[2].plane.ground[1];
    b.z = car->wheels[1].plane.ground[2] - car->wheels[2].plane.ground[2];
    PSVECCrossProduct(&a, &b, &up);
    car->ground_normal = RVec3(Lerp(car->ground_normal.x, up.x, 0.05f), Lerp(car->ground_normal.y, up.y, 0.05f), Lerp(car->ground_normal.z, up.z, 0.05f));
    f32 len = PSVECMag(&car->ground_normal);
    if (len > 0.01f) {
        f32 inv = 1.0f / len;
        car->ground_normal.x = car->ground_normal.x * inv;
        car->ground_normal.y = car->ground_normal.y * inv;
        car->ground_normal.z = car->ground_normal.z * inv;
    } else {
        car->ground_normal.x = 0.0f;
        car->ground_normal.y = 1.0f;
        car->ground_normal.z = 0.0f;
    }
    f32 dn;
    if (car->bad_landing_bounce_time > 0.001f && (dn = PSVECDotProduct(&car->ground_normal, &car->vel)) > 0.001f &&
        dn < Mph(10.0f) && car->airborne > 0) {
        f32 k = (Mph(10.0f) - dn) * car->Mass() / 0.016683351f;
        RVec3 f;
        f.x = car->ground_normal.x * k;
        f.y = car->ground_normal.y * k;
        f.z = car->ground_normal.z * k;
        car->AddForceAt(f, car->mtx.pos);
    }

    // PROVISIONAL: shared decision scope and declaration ownership are unproven.
    int bad;
    int hard;
    int sunk;
    u32 jump;
    u32 ramp;
    ramp = (GetPhysicsRaceOpts()->type >> 20) & 1;
    jump = (GetPhysicsRaceOpts()->type >> 21) & 1;
    bool stunt = ramp || jump;
    if (stunt && car->airborne && car->airTime > 0.35f) {
        f32 sink = -PSVECDotProduct(&car->ground_normal, &car->vel);
        f32 lim = LerpClamped(landingTune.v[5], landingTune.v[4], InvLerp(2.9f, 3.0f, car->airTime));
        if (jump) {
            lim = driveTune.v[4];
        }
        HVec dir = car->vel;
        f32 inv = 1.0f / MaxF(1.0f, PSVECMag(&car->vel));
        dir.x = dir.x * inv;
        dir.y = dir.y * inv;
        dir.z = dir.z * inv;
        f32 into = -PSVECDotProduct(&dir, &car->ground_normal);
        RVec3 slope;
        RVec3 ahead;
        RVec3 behind;
        CbProbe(&ahead, &behind, &car->mtx.pos, &car->vel, 0.5f, -2.0f);
        ahead.y = GetGroundHeightKeepHint(car->hint, ahead.x, ahead.z);
        behind.y = GetGroundHeightKeepHint(car->hint, behind.x, behind.z);
        slope.x = ahead.x - behind.x;
        slope.y = ahead.y - behind.y;
        slope.z = ahead.z - behind.z;
        inv = 1.0f / MaxF(0.01f, PSVECMag(&slope));
        slope.x = slope.x * inv;
        slope.y = slope.y * inv;
        slope.z = slope.z * inv;
        f32 flat = PSVECDotProduct(&slope, &car->ground_normal);
        int smooth = 0;
        if (0.5f * (flat / -0.2f + into / 0.4f) > 1.0f && gCarHardLandingEnabled) {
            smooth = 1;
        }
        f32 tilt = PSVECDotProduct(&car->ground_normal, &car->mtx.rot.y);
        bad = 0;
        hard = 0;
        if (!smooth && tilt > lim && car->airTime > landingTune.v[1]) {
            hard = 1;
        }
        if (hard && sink < landingTune.v[8]) {
            bad = 1;
        }
        if (!IsOverWater(car->mtx.pos)) {
            if (ramp) {
                if (tilt < 0.9f && car->airTime > 0.5f) {
                    if (!((f32)__fabs(gBadLandingBounceTime) <= __float_epsilon[0])) {
                        ((CarSoundBase*)car->car_sound)->vf24();
                    }
                    car->bad_landing_bounce_time = gBadLandingBounceTime;
                    AwardBetaCar(car->index, 2, 0.9f - tilt);
                } else if (bad && !(!NearZero(car->damage))) {
                    car->driveBoostActive = 0;
                    f32 b2;
                    f32 boost = landingTune.v[0];
                    b2 = car->f2CC * GetLandingBoostTime() + car->airTime * GetLandingAirTimeBoostFactor();
                    boost = MinF(b2, boost);
                    car->boostTime = car->setupA.jbTime * boost;
                    AwardBetaCar(car->index, 1, sink);
                    TutorialEvent(2, car->index, 0);
                    ((CarSoundBase*)car->car_sound)->vf20();
                } else {
                    ((CarSoundBase*)car->car_sound)->Land(sink);
                }
            }
            if (jump && HasCarReachedJumpAirTime(car) && IsCarInBoostArea(car->index)) {
                AwardBetaCar(car->index, 0, 0.0f);
                if (bad) {
                    AwardBetaCar(car->index, 1, sink);
                }
            }
        }
    }
    if (car->airTime > 0.35f) {
        f32 sink = -PSVECDotProduct(&car->ground_normal, &car->vel);
        if (sink > Mph(30.0f) &&
            (car->mtx.pos.y - car->wheels[3].plane.ground[1] - 4.0f * (0.016683351f * sink) < 0.0f || car->airborne)) {
            f32 ex = MaxF(sink - Mph(30.0f), 0.0f);
            f32 k = ex * car->mass / 0.016683351f;
            RVec3 f;
            f.x = car->ground_normal.x * k;
            f.y = car->ground_normal.y * k;
            f.z = car->ground_normal.z * k;
            car->AddForceAt(f, car->mtx.pos);
        }
    }
    if (car->airborne && car->airTime > 0.35f) {
        HVec right = car->mtx.rot.x;
        f32 slide = -PSVECDotProduct(&right, &car->vel);
        f32 t = Clamp01(InvLerp(0.35f, 1.5f, car->airTime));
        f32 lt = Lerp(0.0f, 0.5f, t);
        f32 d;
        if (slide > 0.0f) {
            d = MaxF(slide - Mph(5.0f), 0.0f);
        } else {
            d = MinF(Mph(5.0f) + slide, 0.0f);
        }
        // PROVISIONAL: named lateral-gain value ownership is unproven.
        f32 lateralGain = lt * d;
        f32 mass2 = car->mass;
        f32 k = lateralGain * mass2 / 0.016683351f;
        RVec3 f;
        f.x = right.x * k;
        f.y = right.y * k;
        f.z = right.z * k;
        f32 n = -PSVECDotProduct(&car->ground_normal, &f);
        f.x = f.x + car->ground_normal.x * n;
        f.y = f.y + car->ground_normal.y * n;
        f.z = f.z + car->ground_normal.z * n;
        car->AddForceAt(f, car->mtx.pos);
    }
    if (NearZero(car->damage) && car->airTime > 0.15f &&
        NearZero(car->f2650)) {
        f32 stall = MinF(1.0f, 10.0f * car->stallTime);
        const f32 inputPitch = car->pitchInput;
        f32 pitch = inputPitch + 0.75f * stall * GetRandomFloatInRange(4, -1.0f, 1.0f);
        f32 roll = BodyRollInput(car);
        HVec fl = car->vel;
        fl.y = 0.0f;
        f32 m = MaxF(1.0f, PSVECMag(&fl));
        f32 inv = 1.0f / m;
        fl.x = fl.x * inv;
        fl.y = fl.y * inv;
        fl.z = fl.z * inv;
        if (PSVECDotProduct(&fl, &car->mtx.rot.z) < -0.2f) {
            TScale(&fl, &fl, -1.0f);
        }
        f32 nose = PSVECDotProduct(&fl, &car->mtx.rot.y);
        f32 wantP = DesiredNose(pitch, nose);
        f32 wantR = -roll - car->mtx.rot.x.y * (1.0f - FAbs(car->mtx.rot.z.y));
        f32 wp = PSVECDotProduct(&car->avel, RightOf(car));
        f32 wr = PSVECDotProduct(&car->avel, &car->mtx.rot.z);
        f32 gainP = car->f2680 ? 1.0f : 0.25f;
        f32 gainR = car->f2680 ? 1.0f : 0.25f;
        f32 lead = 5.0f * LerpRange(0.15f, 0.5f, 0.0f, 0.5f, car->airTime);
        if (!car->f2680) {
            lead = 0.0f;
        }
        f32 tp = gainP * (car->inertia.x * ((wantP - wp) + lead * (pitch - nose))) / 0.016683351f;
        RVec3 t;
        t.x = car->mtx.rot.x.x * tp;
        t.y = car->mtx.rot.x.y * tp;
        t.z = car->mtx.rot.x.z * tp;
        f32 tr = gainR * (car->inertia.z * (wantR - wr)) / 0.016683351f;
        t.x = t.x + car->mtx.rot.z.x * tr;
        t.y = t.y + car->mtx.rot.z.y * tr;
        t.z = t.z + car->mtx.rot.z.z * tr;
        car->AddTorque(t);
    }
    if (car->f2648 == 7) {
        RVec3 side;
        UpCross(&side, &car->mtx.rot.z);
        side.y = 0.0f;
        // PROVISIONAL: held side-speed and mass input ownership is unproven.
        f32 sideSpeed = -PSVECDotProduct(&car->vel, &side);
        f32 sideMass = car->mass;
        f32 k = 0.5f * (sideSpeed * sideMass);
        RVec3 f;
        f.x = side.x * k;
        f.y = side.y * k;
        f.z = side.z * k;
        car->AddForceAt(f, car->mtx.pos);
    }
    f32 stalled = car->stallTime;
    car->stallTime = 0.0f;
    if (car->f2648 == 7) {
        if (!car->f2624 && car->boostHeld && car->boostHeldTime < 0.15f && car->airTime >= -0.1f &&
            car->airTime <= 0.25f && car->speed > 20.0f) {
            car->f2624 = 1;
        }
        if (car->f2624 && car->airTime >= 0.3f && (car->f2624 = 0, car->vel.y > Mph(5.0f)) &&
            (f32)__fabs(car->overheatTime) <= __float_epsilon[0] && NearZero(car->damage)) {
            car->f2625 = 1;
            s32 id = car->index;
            AppendPhysEvent(13, &id, 4);
            ((CarSoundBase*)car->car_sound)->vf28();
            AwardBetaCar(car->index, 6, 0.0f);
            TutorialEvent(1, car->index, 0);
            KickUp(car, car->mass);
        }
        f32 top = Mph(GetCarTopSpeed(car));
        car->air_speed = MinF(car->air_speed, 0.9f * top);
        f32 flat = sqrt(Sq(car->vel.x) + Sq(car->vel.z));
        int nosedive = 0;
        f32 dive = -car->pitchInput;
        if (gEnableStalling && car->type == 'PCAR' && dive > 0.0f && dive > 0.9f) {
            car->stallTime = MinF(0.016683351f + stalled, 1.0f);
            dive = Lerp(0.9f, -0.5f, Ramp(car->stallTime, 0.5f, 1.0f));
            nosedive = 1;
        }
        f32 lean = MinF(1.0f, 6.0f * dive);
        lean = lean > -1.0f ? lean : -1.0f;
        if (car->airTime > 1.0f) {
            CbLeanEvent ev;
            ev.id = car->index;
            ev.lean = lean;
            ev.dive = nosedive;
            AppendPhysMsg(15, &ev, sizeof(ev));
        }
        // PROVISIONAL: actual glide-force scale declaration scope is unproven.
        f32 one;
        f32 target;
        if (lean < 0.0f) {
            target = LerpRange(0.0f, -0.35f, car->air_speed, 0.9f * car->air_speed, lean);
            airLift = airLift + lbl_8055A3B0 * -lean;
        } else {
            target = LerpRange(0.0f, 0.35f, car->air_speed, MinF(1.1f * car->air_speed, top), lean);
        }
        target -= Mph(20.0f) * car->brake_input;
        f32 want = target;
        HVec dir = car->vel;
        dir.y = 0.0f;
        f32 m = MaxF(0.01f, PSVECMag(&dir));
        one = 1.0f;
        f32 inv = one / m;
        dir.x = dir.x * inv;
        dir.y = dir.y * inv;
        dir.z = dir.z * inv;
        if (want < flat) {
            one = one + 4.0f * car->brake_input;
        }
        // PROVISIONAL: named glide speed-error and mass input ownership is unproven.
        f32 speedError = want - flat;
        f32 glideMass = car->mass;
        f32 k = one * (speedError * glideMass);
        RVec3 f;
        f.x = dir.x * k;
        f.y = dir.y * k;
        f.z = dir.z * k;
        car->AddForceAt(f, car->mtx.pos);
    }
    if (car->type == 'PCAR') {
        f32 x = car->mtx.pos.x;
        f32 z = car->mtx.pos.z;
        f32 floor = MaxF(0.0f, GetTerrainMorphSpeedAt(car->hint, car->mtx.pos.x, car->mtx.pos.z));
        car->f2688 = MaxF(0.0f, car->f2688 - 2.0f * 0.016683351f);
        int high = floor > Mph(15.0f);
        if (high) {
            RVec3 f;
            if (car->mtx.pos.y - 0.915f < GetHeightfieldHeight(&f, x, z) && car->vel.y < floor) {
                f32 push = 2.5f * 9.81f + (floor - car->vel.y);
                f.y = push * car->mass / 0.016683351f;
                f.x = 0.0f;
                f.z = 0.0f;
                car->AddForceAt(f, car->mtx.pos);
                DebugPrint("%d: terrain morph pants-kick: %.2f MPH, terr %.2f MPH", gPhysicsFrame, push / 0.44444445f, floor / 0.44444445f);
                if ((f32)__fabs(car->f2688) <= __float_epsilon[0]) {
                    AwardBetaCar(car->index, 8, 0.0f);
                }
                car->f2688 = 1.0f;
            }
            if (!((f32)__fabs(car->f2688) <= __float_epsilon[0])) {
                car->f2688 = 1.0f;
            }
        } else if (!((f32)__fabs(car->f2688) <= __float_epsilon[0])) {
            if (car->vel.y > Mph(2.0f)) {
                car->f2688 = 1.0f;
            }
            if (car->airborne == 4 || !NearZero(car->damage)) {
                car->f2688 = 0.0f;
            }
        }
    }
    if (car->boostTime > __float_epsilon[0] && !car->driveBoostActive && car->airTime < 0.1f &&
        car->speed > Mph(10.0f)) {
        s32 id = car->index;
        AppendPhysMsg(14, &id, 4);
    }
    car->overheatTime = MaxF(0.0f, car->overheatTime - 0.016683351f);
    car->bad_landing_bounce_time = MaxF(0.0f, car->bad_landing_bounce_time - 0.016683351f);
    car->boostTime = MaxF(-3.0f, car->boostTime - 0.016683351f);
    if (car->turboTimeLeft > __float_epsilon[0]) {
        car->boostTime = MaxF(car->boostTime, car->turboTimeLeft);
        car->turboTimeLeft = MaxF(car->turboTimeLeft - 0.016683351f, 0.0f);
        if (!GetBetaMeterTotal(car->index)) {
            s32 id = car->index;
            AppendPhysMsg(16, &id, 4);
        }
    }
    if (car->airborne > 0 && car->airTime > 0.75f && gHeatMode && car->car_type == kCarPlayer) {
        TryShowPopup(5, 1);
    }
    if (car->airborne == 0) {
        car->airTime += 0.016683351f;
    } else {
        car->airTime = 0.0f;
        sqrt(Sq(car->vel.x) + Sq(car->vel.z));
        car->air_speed = car->speed;
    }
    sunk = 0;
    if (HasWater()) {
        sunk = 1;
        for (int i = 0; i < 4; i++) {
            CbWheel c = car->wheels[i];
            RVec3 pt;
            ObRotateRows(&pt, (const f32*)&car->mtx, c.local);
            pt.x = pt.x + car->mtx.pos.x;
            pt.y = pt.y + car->mtx.pos.y;
            pt.z = pt.z + car->mtx.pos.z;
            if (pt.y > GetWaterHeight()) {
                sunk = 0;
                break;
            }
        }
    }
    if (sunk) {
        car->overheatTime = 0.0f;
    }
    int deep = 0;
    if (HasWater() && car->mtx.pos.y < 0.25f + GetWaterHeight()) {
        deep = 1;
    }
    if (car->timeInWater > 0.01f || (car->airborne > 0 && IsOverWater(car->mtx.pos) && deep)) {
        if ((f32)__fabs(car->timeInWater) <= __float_epsilon[0]) {
            ((CarSoundBase*)car->car_sound)->vf30();
            if (NearZero(car->damage)) {
                CrashCar(car);
            }
        }
        f32 k = -2.0f * car->Mass();
        RVec3 f;
        car->timeInWater += 0.016683351f;
        f.x = car->vel.x * k;
        f.y = car->vel.y * k;
        f.z = car->vel.z * k;
        car->AddForceAt(f, car->mtx.pos);
        f32 surf = 0.35f + GetWaterHeight();
        f32 grow = Lerp(1.0f, 0.2f, Ramp(car->timeInWater, 0.7f, 1.5f));
        RVec3 front;
        TAddS(&front, &car->mtx.pos, &car->mtx.rot.z, 2.0f);
        f32 df = Ramp(front.y, surf, surf - 0.4f);
        f32 lf = Lerp(0.0f, 1.0f, df);
        f32 tf = Ramp(car->timeInWater, 0.0f, 0.3f);
        f32 liftF = Lerp(0.2f, 1.0f, tf);
        liftF *= 0.5f * grow;
        f32 pushF = lf * liftF;
        pushF *= car->Mass();
        pushF /= 0.016683351f;
        RVec3 ff(0.0f, pushF, 0.0f);
        car->AddForceAt(ff, front);
        RVec3 back;
        TAddS(&back, &car->mtx.pos, &car->mtx.rot.z, -2.0f);
        f32 db = Ramp(back.y, surf, surf - 0.4f);
        f32 lb = Lerp(0.0f, 1.0f, db);
        f32 tb = Clamp01(InvLerp(0.2f, 0.8f, car->timeInWater));
        f32 liftB = Lerp(0.1f, 1.0f, tb);
        liftB *= 0.3f * grow;
        f32 pushB = lb * liftB;
        pushB *= car->Mass();
        pushB /= 0.016683351f;
        RVec3 fb(0.0f, pushB, 0.0f);
        car->AddForceAt(fb, back);
    } else {
        car->timeInWater = 0.0f;
    }
    f32 cool;
    if (car->airTime < 0.4f) {
        if (sunk) {
            cool = heatTune.v[2];
        } else {
            cool = heatTune.v[0];
        }
    } else {
        cool = heatTune.v[1];
    }
    f32 heat = MaxF(0.0f, car->engineHeat - 0.016683351f * cool);
    car->engineHeat = heat;
    car->usingBoost = 0;
    if (gHeatMode) {
        if (!NearZero(car->damage) && car->type == 'PCAR') {
            car->engineHeat = MinF(car->engineHeat, heatTune.v[7]);
        }
        if (car->boostTime < 0.1f && car->boostHeld && car->airTime < 0.2f &&
            car->engineHeat < 1.001f && car->overheatTime < 0.001f &&
            NearZero(car->damage)) {
            car->engineHeat = MinF(1.0f, car->engineHeat + 0.016683351f * (car->setupA.ebHeat * (heatTune.v[3] * car->boost_heat_factor)));
            car->usingBoost = 1;
        }
        if (car->airborne >= 3) {
            int boosting = 1;
            if (!CarHot(car) && !car->usingBoost) {
                boosting = 0;
            }
            if (!boosting || !CarOnGas(car)) {
                if (car->speed > car->speed_limit) {
                    f32 over = Ramp(car->speed, car->speed_limit, Mph(5.0f) + car->speed_limit);
                    // PROVISIONAL: named speed-cap blend ownership is unproven.
                    f32 dragBlend = -Lerp(0.0f, 1.0f, over);
                    f32 k = heatTune.v[12] * (9.81f * (dragBlend * car->Mass())) / car->speed;
                    RVec3 f;
                    f.x = car->vel.x * k;
                    f.y = car->vel.y * k;
                    f.z = car->vel.z * k;
                    if (car->type == 'PCAR') {
                        car->AddForceAt(f, car->mtx.pos);
                    }
                }
            }
        }
        if (car->engineHeat > 0.99f && car->overheatTime < 0.01f) {
            car->engineHeat = heatTune.v[6];
            car->overheatTime = heatTune.v[8];
            TryShowPopup(6, 1);
            ((CarSoundBase*)car->car_sound)->vf14();
        }
    }
    f32 vol = GetCarRumbleLevel(car->index);
    bool loud = CarOnGas(car) && CarHot(car);
    f32 want = loud ? 1.0f : 0.0f;
    f32 dvc = MaxF(MinF(2.0f * 0.016683351f, want - vol), -2.0f * 0.016683351f);
    SetCarRumbleLevel(car->index, vol + dvc);
    int trick = 0;
    if (NearZero(car->damage) && NearZero(car->f2650)) {
        f32 yaw = (1.0f / 3.0f) * (car->forwardSpeed * (car->steerAmount * car->wheel_lock));
        f32 sp = PSVECMag(&car->vel);
        f32 m = MaxF(sp, 1.0f);
        RVec3 t;
        RVec3 dir;
        f32 inv = 1.0f / m;
        dir.x = car->vel.x * inv;
        dir.y = car->vel.y * inv;
        dir.z = car->vel.z * inv;
        if (car->f2680) {
            RVec3 d2;
            d2.y = 0.25f * dir.y;
            d2.x = dir.x;
            d2.z = dir.z;
            RVec3 side;
            PSVECCrossProduct(&d2, &car->mtx.rot.z, &side);
            f32 g = GetCarGear(car) < 0 ? 0.0f : 1.0f;
            f32 st = car->steerAmount * g;
            f32 lat = PSVECDotProduct(&side, &car->mtx.rot.y);
            f32 want = 3.0f * (20.0f * (0.6f * st - lat));
            f32 t = Ramp(car->speed, Mph(50.0f), Mph(160.0f));
            yaw = Lerp(yaw, want, t);
        }
        f32 now = PhysicsTime();
        if (car->f2638 == 0 && car->f2644 > 0 &&
            (now - car->f2634 > 0.6f || car->airTime < 0.1f)) {
            AwardBetaCar(car->index, 7, (f32)car->f2644);
            car->f2644 = 0;
            trick = 1;
        }
        if (car->airTime < 0.5f) {
            car->f263C = 0;
            if (car->f2638) {
                car->f2638 = 0;
                if (car->f2644 > 1) {
                    AwardBetaCar(car->index, 7, (f32)(car->f2644 - 1));
                    trick = 1;
                }
            }
            car->f2644 = 0;
        }
        if (car->f2638) {
            CbSpinEvent ev;
            ev.id = car->index;
            ev.left = car->f2638 == 1;
            AppendPhysMsg(17, &ev, sizeof(ev));
        }
        if (gEnableAirSpin && car->type == 'PCAR' && car->airTime > 0.5f && car->speed > Mph(30.0f) &&
            !car->f2638) {
            int held = 0;
            if (car->brake_input > 0.2f && car->boostHeld) {
                held = 1;
            }
            if (car->steerAmount < -0.75f) {
                car->f2628 = now;
            }
            if (car->steerAmount > 0.75f) {
                car->f262C = now;
            }
            if (!held) {
                car->f2630 = now;
            }
            if (car->f2644 == 0 && !held) {
                car->f2628 = -1000.0f;
                car->f262C = -1000.0f;
            }
            f32 l = car->f2628;
            // PROVISIONAL: right-time field and earliest-time value ownership are unproven.
            f32 gap = AbsFloat(l - car->f262C);
            f32 earliestSpin = MinF(l, car->f262C);
            int side = car->f2628 > car->f262C ? 1 : 2;
            if (gap < 0.6f && now - earliestSpin < 1.0f && held &&
                (car->f263C == 0 || side == car->f263C)) {
                car->f2638 = side;
                car->f263C = side;
                car->f2640 = 0;
                f32 spin = PSVECDotProduct(&car->avel, &car->mtx.rot.y);
                f32 sgn = car->f2638 == 1 ? -1.0f : 1.0f;
                if (sgn * spin < -0.1f && car->f2644 == 0) {
                    car->f2638 = 0;
                } else {
                    car->f2628 = now;
                    car->f262C = 0.0f;
                    car->f2644 = car->f2644 + 1;
                }
            }
        } else {
            if (car->f2638) {
                f32 sgn = car->f2638 == 1 ? -1.0f : 1.0f;
                yaw = (10.0f * 6.2831855f) * sgn;
                PlainRVec3 fwd = car->mtx.rot.z;
                fwd.y = 0.0f;
                PlainRVec3 v = dir;
                v.y = 0.0f;
                int behind = PSVECDotProduct(&fwd, &v) < 0.0f;
                if (behind) {
                    car->f2640 = 1;
                }
                if (!behind && car->f2640) {
                    car->f2638 = 0;
                    car->f2628 = 0.0f;
                    car->f262C = 0.0f;
                    car->f2634 = now;
                }
            }
        }
        f32 spin = PSVECDotProduct(&car->avel, &car->mtx.rot.y);
        f32 sk = Lerp(1.0f, 0.1f, Ramp(car->speed, Mph(15.0f), Mph(70.0f)));
        f32 e = car->scale;
        f32 m2 = 30000.0f * Sq(e);
        f32 lt = Lerp(1.0f, 0.2f, Ramp(car->airTime, 0.1f, 0.3f));
        f32 k = m2 * lt * (yaw * sk - spin);
        t.x = car->mtx.rot.y.x * k;
        t.y = car->mtx.rot.y.y * k;
        t.z = car->mtx.rot.y.z * k;
        car->AddTorque(t);
    }
    int spins = car->f2644 - (car->f2638 != 0);
    if (spins > 0 && !trick) {
        AwardBetaCar(car->index, 9, (f32)spins);
    }
    if (car->airborne < 3) {
        f32 grav = car->gravity_boost;
        f32 gravUp = car->down_gravity_boost;
        if (car->airborne == 0) {
            f32 pitch = car->pitchInput;
            if (pitch < -0.01f) {
                f32 ap = AbsFloat(pitch);
                grav = Lerp(grav, 0.5f * grav, ap);
                gravUp = Lerp(gravUp, 0.5f * gravUp, ap);
            } else if (pitch > 0.01f) {
                f32 ap = AbsFloat(pitch);
                grav = Lerp(grav, 0.5f + grav, ap);
                gravUp = Lerp(gravUp, 0.5f + gravUp, ap);
            }
        }
        if (!car->f2625 && car->airTime >= 0.3f) {
            f32 s = Lerp(1.0f, gAirGravityScale, car->air_gravity_blend);
            grav = grav * s;
            gravUp = gravUp * s;
        }
        airLift = airLift + (car->vel.y > 0.0f ? grav : gravUp);
        LiftUp(car, airLift * (9.81f * -car->mass));
        car->air_gravity = 9.81f * (1.0f + airLift);
    }
    car->f26D0 = fn_801DCEC0(*car->hint, car->mtx.pos.x, car->mtx.pos.z);
    car->f26CC = Lerp(car->f26CC, car->f26D0, 0.1f);
    f32 speed = car->speed;
    if (speed < 0.5f && car->drive_throttle < 0.1f && car->brake_input > 0.9f) {
        car->stuckTime += 0.016683351f;
    } else {
        car->stuckTime = 0.0f;
    }
    u32 stuck = car->stuckTime > 2.0f;
    if (stuck != car->stuck) {
        car->stuck = stuck;
        SetMassListFlag(car->index, stuck);
    }
    if (car->squishy) {
        RVec3 a;
        ScaleTo(&a.x, &car->squish_offset.x, -30.0f);
        TAddS(&a, &a, &car->squish_velocity, -3.0f);
        if (car->airborne > 0) {
            f32 s = BodyRollInput(car);
            car->f26FC = car->pitchInput;
            a.x = a.x + 2.0f * s;
        }
        a.y = a.y + 10.0f * car->f26FC * (1.0f - Sq(car->steerAmount));
        RVec3 acc;
        MulVecT(&acc, &car->accel, &car->mtx.rot);
        TAddS(&a, &a, &acc, -0.02f);
        TAddS(&car->squish_velocity, &car->squish_velocity, &a, 0.016683351f);
        TAddS(&car->squish_offset, &car->squish_offset, &car->squish_velocity, 0.016683351f);
        if (car->f26FC > 0.3f) {
            f32 k = 2.0f * (9.81f * (car->squish_velocity.y * car->mass));
            RVec3 f;
            f.x = car->mtx.rot.y.x * k;
            f.y = car->mtx.rot.y.y * k;
            f.z = car->mtx.rot.y.z * k;
            car->AddForceAt(f, car->mtx.pos);
        }
    }
}


}  // extern "C"

void CarBody::PostStep(void) {
    UpdateFlappingParts(this); }


extern "C" {

// One physics step for every live car: run each body's pre-step (PreStepCarBody), feed contacts, accumulated forces
// and the body state into the solver records, step the solver, then per car apply drag, boost, lift and
// air-control forces, read the solved pose and velocities back, rebuild the four wheels' contact state, and work
// out the throttle/brake/steer limits (water, offroad, airborne, boost) before the drive model update.

// Name unproven.
static inline f32 ForwardBrakingForce(f32 forward, f32 mass, f32 amount) {
    f32 force = 0.55181247f * (-forward * mass);
    return force * amount;
}

/* Helper name unproven: one solver vector from three floats. */
static inline void SolSet(CbSolVec* d, f32 x, f32 y, f32 z) { *d = CbSolVec4(x, y, z); }

/* Helper name unproven */
static inline void CbSet3(f32* d, f32 x, f32 y, f32 z) {
    d[0] = x;
    d[1] = y;
    d[2] = z;
}

static inline void CbMotion(u8* car, const RVec3& vel, const RVec3& avel, f32 ox, f32 oy, const HVec& o, f32 k, f32 nk) {  // name unproven
    f32 ax = vel.x * k + *(f32*)(car + 0x118) * nk;
    ((CarBody*)car)->accel.x = ax;
    f32 ay = Mul(vel.y, k);
    ay += Mul(((CarBody*)car)->vel.y, nk);
    ((CarBody*)car)->accel.y = ay;
    f32 px = ax - ox;
    f32 py = ay - oy;
    ((CarBody*)car)->accel.z = vel.z * k + Mul(((CarBody*)car)->vel.z, nk);
    ((CarBody*)car)->aaccel.x = avel.x * k + Mul(((CarBody*)car)->avel.x, nk);
    ((CarBody*)car)->aaccel.y = avel.y * k + Mul(((CarBody*)car)->avel.y, nk);
    ((CarBody*)car)->aaccel.z = CbAdd(avel.z * k, Mul(((CarBody*)car)->avel.z, nk));
    ((CarBody*)car)->vel.x = vel.x;
    ((CarBody*)car)->vel.y = vel.y;
    ((CarBody*)car)->vel.z = vel.z;
    ((CarBody*)car)->avel.x = avel.x;
    ((CarBody*)car)->avel.y = avel.y;
    ((CarBody*)car)->avel.z = avel.z;
    ((CarBody*)car)->push.x = px;
    ((CarBody*)car)->push.y = py;
    ((CarBody*)car)->push.z = CbSub(((CarBody*)car)->accel.z, o.z);
}

void StepCarBodies(void) {
    CbSolMass* mass;
    CbSolContact* contact;
    CbSolCross* cross;
    CbSolCx* cx;
    s32 n;
    s32 i;
    UpdatePlayerCarControls();
    if (IsInterludePlaying() == 0) {
        UpdateAiDriversHook();
    }
    UpdateInterludeAiOrders();
    GetGameMode()->sC8();
    n = 0;
    GetMassListArrays(&mass, &contact, &cross, &cx, &n);
    for (i = 0; i < n; i++) {
        CarBody* car;
        car = gCarBodies[i];
        CbSolMass* m = &mass[i];
        PreStepCarBody(car);
        car->b1E9 = 1;
        if (car->mtx.rot.y.y < 0.0f) {
            Corner* c;
            for (c = car->contacts; c; c = c->next) {
                c->Hit(car);
            }
        }
        RVec3 f;
        RVec3 t;
        car->Flush(&f, &t);
        if (car->stuck) {
            f.x = 0.0f;
            f.y = 0.0f;
            f.z = 0.0f;
            t.x = 0.0f;
            t.y = 0.0f;
            t.z = 0.0f;
        }
        RVec3 F(m->force.x, m->force.y, m->force.z);
        RVec3 T(m->torque.x, m->torque.y, m->torque.z);
        F += f;
        T += t;
        SolSet(&m->force, F.x, F.y, F.z);
        SolSet(&m->torque, T.x, T.y, T.z);
        if (PSVECDotProduct(&car->avel, &car->avel) > 100.0f) {
            PSVECNormalize(&car->avel, &car->avel);
            ScaleTo(&car->avel.x, &car->avel.x, 10.0f);
        }
        SolSet(&m->pos, car->mtx.pos.x, car->mtx.pos.y, car->mtx.pos.z);
        SolSet(&m->vel, car->vel.x, car->vel.y, car->vel.z);
        SolSet(&m->avel, car->avel.x, car->avel.y, car->avel.z);
    }
    PostUpdateAllCars();
    for (i = 0; i < n; i++) {
        CbSolMass* m;
        f32 lim;
        int wh;
        f32 bk2;
        f32 air;
        CarBody* car;
        int off;
        car = gCarBodies[i];
        SurfType* st;
        m = &mass[i];
        CbSolContact* c = &contact[i];
        CbSolCross* x;
        CbSolCx* e;
        int grounded;
        f32 airK;
        f32 hold;
        u8 player;
        f32 slide;
        int surf;
        f32 s6;
        int landing;
        int wet2;
        f32 cut;
        f32 s;
        x = &cross[i];
        e = &cx[i];
        CbVec4 grip4 = CbVec4(x->vB0);
        f32 lb = 0.0f;
        air = MaxF(MinF(1.0f, 1.0f - car->speed), lb);
        f32 ds;
        f32 grip;
        airK = AddScaledF(1.0f, air, 3.0f);
        surf = 0;
        for (int k = 0; k < 4; k++) {
            surf = e->surface[k] > surf ? e->surface[k] : surf;
        }
        f32 wet;
        f32 hb;
        st = GetSurfType(surf);
        f32 bk;
        if (!NearZero(car->f2650)) {
            wet = Lerp(0.1f, 1.0f, Ramp(4.0f - car->f2650, 0.25f, 0.5f));
        } else {
            wet = 1.0f;
        }
        f32 slip;
        grip = Mul(st->grip, wet);
        slip = st->slip * wet;
        f32 gas;
        f32 steerK;
        landing = 0;
        if (gPhysicsTime - car->last_hit_time < 0.5f && car->speed < Mph(20.0f)) {
            landing = 1;
        }
        if (car->airborne >= 3 && !landing) {
            f32 k;
            f32 drag;
            f32 speed = PSVECMag(&car->vel);
            speed = speed > 1.0f ? speed : 1.0f;
            drag = 9.81f * (-st->drag * car->Mass()) / speed;
            f32 force[3];
            force[0] = car->vel.x * drag;
            force[1] = car->vel.y * drag;
            force[2] = car->vel.z * drag;
            GetPhysicsRaceOpts();
            f32 top = Mph(GetCarTopSpeed(car));
            if (CarHot(car) && car->speed < top && car->brake_input < 0.1f &&
                GetCarGear(car) > 0) {
                f32 weightScale = 9.81f * GetCarBoostStrength(car);
                f32 k = weightScale * (car->throttleInput * car->Mass());
                AddScaled(force, &car->mtx.rot.z, k);
            }
            if (car->f5EC > 0.01f && GetCarGear(car) > 0 && car->brake_input < 0.1f &&
                car->throttleInput > 0.5f) {
                f32 k = 9.81f * (lbl_8055E4E8[1] * (car->throttleInput * car->Mass()));
                AddScaled(force, &car->mtx.rot.z, k);
            }
            if (car->boostTime > -2.0f || car->brake_input > 0.25f || car->f5EC > 0.01f) {
                f32 fwd = PSVECDotProduct(RightOf(car), &car->vel);
                f32 b = MaxF(2.0f + car->boostTime, car->brake_input);
                f32 k = ForwardBrakingForce(fwd, car->mass, Clamp01(b));
                AddScaled(force, &car->mtx.rot.x, k);
            }
            speed = PSVECMag(&car->vel);
            speed = speed > 1.0f ? speed : 1.0f;
            k = 9.81f * (-1.5f * car->mass) * car->brake_input / speed;
            f32 dv[3];
            dv[0] = car->vel.x * k;
            dv[1] = car->vel.y * k;
            dv[2] = car->vel.z * k;
            force[0] = force[0] + dv[0];
            force[1] = force[1] + dv[1];
            force[2] = force[2] + dv[2];
            if (car->usingBoost && car->speed < top) {
                f32 boost = heatTune.v[5] * car->f2D8;
                boost = boost * car->setupA.ebStrength * 9.81f;
                f32 hi = 0.6f * boost;
                f32 lo = 2.4f * boost;
                f32 t = InvLerp(Mph(60.0f), Mph(140.0f), car->speed);
                f32 boostScale = LerpClamped(lo, hi, t);
                k = boostScale * (car->throttleInput * car->Mass());
                AddScaled(force, &car->mtx.rot.z, k);
            }
            car->AddForceAt(*(const RVec3*)force, car->mtx.pos);
        }
        CbVec4 v = CbVec4(x->pts[6]);
        f32 brake;
        if (car->airTime > 0.25f) {
            s6 = v.w * heatTune.v[4];
        } else {
            s6 = v.w;
        }
        v.x = s6;
        x->pts[6] = v.Sol();
        grip4.x = grip4.x * grip;
        grip4.y = grip4.y * grip;
        grip4.z = grip4.z * (airK * slip);
        grip4.w = grip4.w * (slip * airK);
        x->vA0 = grip4.Sol();
        wh = car->damaged_wheel;
        if (wh >= 0) {
            f32 a;
            f32 b;
            a = car->wheels[wh].spin;
            f32 s1[4] = {0};
            f32 s0[4] = {0};
            s1[wh] = (a - 6.2831855f) * ((a - 3.1415927f) * (0.09829f * a)) * DegToRad(5.0f);
            b = fmod(1.5707964f + a, 6.2831855f);
            s0[wh] = -((b - 6.2831855f) * ((b - 3.1415927f) * (0.09829f * b))) * DegToRad(5.0f);
            x->v130 = CbSolVec4(s1[0], s1[1], s1[2], s1[3]);
            x->v140 = CbSolVec4(s0[0], s0[1], s0[2], s0[3]);
        }
        player = U32(car, 0x10) == 'PCAR' && ((*(CbFlagsV**)((u8*)car + 0x270C))->Flags() & 0x20);
        RMtx fr;
        fr.pos.Set(m->pos.x, m->pos.y, m->pos.z);
        fr.rot.x.Set(m->rot[0].x, m->rot[0].y, m->rot[0].z);
        fr.rot.y.Set(m->rot[1].x, m->rot[1].y, m->rot[1].z);
        fr.rot.z.Set(m->rot[2].x, m->rot[2].y, m->rot[2].z);
        car->mtx = fr;
        car->Transform();
        *car->hint = e->id;
        HVec o = car->accel;
        RVec3 vel(m->vel.x, m->vel.y, m->vel.z);
        RVec3 avel(m->avel.x, m->avel.y, m->avel.z);
        f32 steer;
        f32 throttle;
        int boosting;
        f32 vmax;
        f32 out;
        CbMotion((u8*)car, vel, avel, o.x, o.y, o, 59.94f, -59.94f);
        CbVec4 w0(c->v30);
        CbVec4 w1(c->v10);
        CbVec4 w2(c->v0);
        CbVec4 w3;
        CbVec4 w4(x->v120);
        w3 = x->v130;
        CbVec4 w5(x->v140);
        CbVec4 ctl(c->v190);  // never read: retail copies c->v190 here too (dead stores in its frame); name unproven
        CbVec4 rpm(c->pts[4]);
        CbVec4 w6(x->v70);
        car->engineRpm = rpm.x / (6.2831855f / 60.0f);
        f32 rpmT = car->engineRpm;
        car->speed = PSVECMag(&car->vel);
        car->forwardSpeed = PSVECDotProduct(&car->vel, &car->mtx.rot.z);
        car->f25CC = rpm.y;
        steer = car->steerAmount;
        f32* water;
        grounded = 0;
        for (int j = 0; j < 4; j++) {
            CbWheel* w = &car->wheels[j];
            f32 load = w0[j];
            w->load = load;
            f32 loadN = load / (6.2831855f / 60.0f);
            w->loadN = loadN;
            w->spin = w1[j];
            w1[j] = fmod(6.2831855f + w1[j], 6.2831855f);
            w->prevSlip = w->slip;
            w->slip = w2[j];
            w->steer = asin(steer * w4[j] + w3[j]);
            w->v18 = w5[j];
            CbSet3(w->contact, c->pts[j].x, c->pts[j].y, c->pts[j].z);
            f32 nrm[3];
            CbSet3(nrm, c->pts[9 + j].x, c->pts[9 + j].y, c->pts[9 + j].z);
            CbSet3(w->local, x->pts[j].x, x->pts[j].y, x->pts[j].z);
            w->local[1] -= w6[j];
            u32 fl;
            f32 up = PSVECDotProduct((const Vec*)nrm, &car->mtx.rot.z);
            // The pair is built in a stack object, then copied: retail forwards both stored values (frsp) into the
            // plane fields (fwdsig FWDCOPY, G9).
            f32 pl[2];
            pl[0] = PSVECDotProduct((const Vec*)nrm, RightOf(car));
            pl[1] = up;
            w->plane.nRight = pl[0];
            w->plane.nFwd = pl[1];
            bool gr = nrm[1] > 0.01f;
            w->grounded = gr;
            f32 comp = c->pts[5 + j].W();
            if (comp > 20000.0f) {
                RVec3 zero(0.0f, 0.0f, 0.0f);
                SolSet(&c->pts[5 + j], zero.x, zero.y, zero.z);
                CbVec4 half = CbVec4(c->v30);
                half[j] *= 0.5f;
                c->v30 = CbSolVec4(half.x, half.y, half.z, half.w);
            }
            fl = w->flags & 0xE;
            if (gr) {
                f32 d = comp - 1.4f;
                grounded++;
                w->comp = d > 0.0f ? d : 0.0f;
                int sid = e->surface[j];
                w->groundH = GetGroundSurfaceType(w->plane.ground);
                w->sound = GetSurfType(sid)->sound;
            } else {
                w->comp = 0.0f;
            }
            w->flags = fl;
        }
        car->airborne = grounded;
        c->v10 = w1.Sol();
        ds = car->steerInput - car->steerAmount;
        lim = ds * car->steerAmount > 0.0f ? 7.5f * 0.016683351f : 15.0f * 0.016683351f;
        if (lim < ds) {
            ds = lim;
        }
        ds = MaxF(ds, -lim);
        car->steerAmount = car->steerAmount + ds;
        water = (f32*)&gCarGears[i];
        f32* ground = &gCarElems[i].f0;
        throttle = Clamp01(CbAdd(car->throttleInput, water[1]));
        if (!(GetPhysicsRaceOpts()->type & 0x4000) && !NearZero(car->damage)) {
            throttle = 0.0f;
            car->brake_input = 1.0f;
        }
        if (car->overheatTime > 0.001f) {
            car->damage_state = 10;
            if (car->speed > Mph(heatTune.v[11])) {
                car->brake_input = MaxF(car->brake_input, heatTune.v[10]);
                throttle = car->throttleInput < heatTune.v[9] ? car->throttleInput : heatTune.v[9];
            }
        } else if ((GetPhysicsRaceOpts()->type & 0x80000) && car->engineHeat > 0.625f) {
            car->damage_state = 6;
        } else {
            car->damage_state = 0;
        }
        int down = car->airborne >= 3;
        steerK = car->steerAmount;
        if (player) {
            f32 g = car->setupA.speedSteering;
            f32 sp;
            f32 cl;
            f32 t;
            sp = car->speed;
            if (sp > Mph(35.0f)) {
                cl = sp;
                cl = Mph(100.0f) < cl ? Mph(100.0f) : cl;
                steerK = steerK * (Lerp(1.0f, 1.2692307f + -0.017307691f * cl, g));
            }
            if (sp > 0.0f) {
                t = Clamp01((sp / 20.0f) * 0.44444445f);
                steerK *= 1.0f - 0.5f * t;
                steerK *= 1.0f - 0.6f * t;
            }
        }
        slide = (f32)__fabs(car->f25CC) - 1.3f * (f32)AbsD(car->forwardSpeed) - 3.0f;
        if (0.0f > slide) {
            slide = 0.0f;
        }
        cut = 1.0f;
        if (player) {
            cut = 0.0f;
        } else {
            if (car->steerYawDamping) {
                s = 4.0f * steerK - 0.6f * car->avel.y;
                if (cut < s) {
                    s = cut;
                }
                steerK = MaxF(s, -1.0f);
            }
        }
        gas = throttle;
        if (slide > 0.0f && down) {
            gas = throttle < 1.0f - cut ? throttle : 1.0f - cut;
        }
        brake = car->f25E8;
        throttle = MaxF(gas, (1.0f / 600.0f) * (1800.0f - rpmT));
        if (rpmT > ground[12]) {
            throttle = 0.0f;
        }
        hold = car->handbrake_input;
        bk = Clamp01((rpmT - 1000.0f - 2000.0f * throttle) / 2000.0f);
        brake = bk < brake ? bk : brake;
        if (car->speed > Mph(10.0f) && car->f25CC > Mph(10.0f) + 1.6f * car->speed) {
            throttle = 0.0f;
        }
        if (!NearZero(car->f2650)) {
            throttle = 0.0f;
        }
        if ((f32)!NearZero(water[6])) {  // a bool converted to float
            brake = 0.0f;
        }
        boosting = 1;
        car->f25FC = throttle;
        vmax = car->speed_limit;
        if (!CarHot(car) && !car->usingBoost) {
            boosting = 0;
        }
        if (boosting && CarOnGas(car)) {
            vmax = Mph(GetCarTopSpeed(car)) - Mph(10.0f);
        }
        vmax += Mph(Mul(lbl_8055E4E8[0], car->f5EC));
        off = fn_802B02C8(&car->mtx.pos);
        wet2 = 0;
        if (HasWater() && car->wheels[3].plane.ground[1] < GetWaterHeight()) {
            wet2 = 1;
        }
        if (wet2) {
            vmax = vmax * gWaterSpeedFactor;
        } else if (off) {
            vmax = vmax * gOffroadSpeedFactor;
        }
        if (car->speed > vmax && brake > 0.5f && U32(car, 0x10) == 'PCAR') {
            out = 1.0f - 0.225f * (car->speed - vmax);
            if (0.0f > out) {
                out = 0.0f;
            }
            if (throttle < out) {
                out = throttle;
            }
            boosting = 1;
            if (!CarHot(car) && !car->usingBoost) {
                boosting = 0;
            }
            if (!boosting) {
                throttle = LerpClamped(out, throttle, 1.0f + car->boostTime);
            } else {
                throttle = out;
            }
        }
        out = throttle;
        car->drive_throttle = out;
        car->drive_brake = brake;
        CbVec4 a = CbVec4(x->pts[6]);
        a.w = car->setupA.collideCmHeight - car->setupA.cmHeight;
        f32 zeroMagnitude = (f32)__fabs(car->f2650);
        int isZero = zeroMagnitude <= __float_epsilon[0];
        if (!isZero) {
            f32 off = 0.0f;
            a.w = a.w * off;
        }
        x->pts[6] = a.Sol();
        f32 wa;
        f32 gw = ground[0];
        f32 rx;
        if (rpm.x > 500.0f * 6.2831855f / 60.0f) {
            rx = rpm.x;
        } else {
            rx = 500.0f * 6.2831855f / 60.0f;
        }
        rpm.x = rx;
        rpm.w = gw;
        c->pts[4] = rpm.Sol();
        wa = water[0];
        c->v190 = CbSolVec4(steerK, rpmT < 9500.0f ? out : 0.0f, brake, wa);
        bk2 = car->brake_input;
        hb = 8.0f * hold;
        if (bk2 > hb) {
            hb = bk2;
        }
        c->v1A0 = CbSolVec4(MaxF(0.0f, bk2), MaxF(0.0f, bk2), MaxF(0.0f, hb),
                             MaxF(0.0f, hb));
        UpdateHingedParts(car);
        ((CbStepV*)((u8*&)car->src))->Step();
        car->PostStep();
    }
    fn_801BF1B4();
}


// o = a + b * k
static inline void AddScaled(RVec3* o, const RVec3* a, const RVec3* b, f32 k) {
    o->x = a->x + b->x * k;
    o->y = a->y + b->y * k;
    o->z = a->z + b->z * k;
}

// v times the body rotation (rows at 0x3C).
static inline void SwayRotate(RVec3* out, const RVec3* v, const f32* m) {
    if (out == v) {
        f32 x = Dot3(v->x, m[0], v->y, m[1], v->z, m[2]);
        f32 y = Dot3(v->x, m[3], v->y, m[4], v->z, m[5]);
        f32 z = Dot3(v->x, m[6], v->y, m[7], v->z, m[8]);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(v->x, m[0], v->y, m[1], v->z, m[2]);
        out->y = Dot3(v->x, m[3], v->y, m[4], v->z, m[5]);
        out->z = Dot3(v->x, m[6], v->y, m[7], v->z, m[8]);
    }
}

// Per-frame body update: the effect parts, the settle timer, and the body sway, a damped spring
// (velocity 0x2654, angle 0x2660) driven by the filtered body-space acceleration (0x266C); only the
// pitch is kept, held between -2.5 and 15 degrees.
}  // extern "C"

void CarBody::PostUpdate(void) {
    RVec3 local_accel;
    RVec3 sway_accel;
    CollVolume::PostUpdate();
    if ((CbPart*)engineSound) {
        ((CbPart*)engineSound)->Update(src->IsImpaired());
    }
    if ((CbFx*)tireSound) {
        ((CbFx*)tireSound)->Update();
    }
    if (car_sound) {
        ((CarSoundBase*)car_sound)->Update();
    }
    if (damage_display_delay < 0.5f) {
        damage_display_delay += 0.016683351f;
    } else {
        display_damage = MinF(damage, 0.5f * 0.016683351f + display_damage);
    }
    RVec3* vel = (RVec3*)&sway_velocity_x;
    RVec3* ang = (RVec3*)&sway_angle_x;
    RVec3* acc = (RVec3*)&sway_accel_x;
    SwayRotate(&local_accel, &accel, (f32*)&mtx);
    local_accel.x *= -1.0f;
    local_accel.y *= -1.0f;
    local_accel.z *= -1.0f;
    AddScaled(&sway_accel, &local_accel, acc, -1.5f);
    AddScaled(&sway_accel, &sway_accel, vel, -5.0f);
    AddScaled(&sway_accel, &sway_accel, ang, -100.0f);
    AddScaled(vel, vel, &sway_accel, 0.016683351f);
    AddScaled(ang, ang, vel, 0.016683351f);
    TScale(acc, acc, 0.95f);
    AddScaled(acc, acc, &local_accel, 1.0f - 0.95f);
    acc->z = 0.0f;
    acc->y = 0.0f;
    f32 hi = DegToRad(15.0f);  // upper pitch limit (15 deg): a named local, so retail loads it before the lower clamp
    if (ang->z < -DegToRad(2.5f)) {
        ang->z = -DegToRad(2.5f);
        vel->z = MaxF(vel->z, 0.0f);
    }
    ang->z = MinF(hi, ang->z);
}

extern "C" {


extern f32 gPhysicsTickAlpha;  // render interpolation factor between the last two physics steps
extern s32 gPhysicsFrame;  // frame counter
void UpdateCarDamageModel(CarBody* body, CarDrawState* draw_state);
s32 GetCarGear(CarBody* body);
void FillCarFlappingParts(CarBody* car, CarDrawState* draw_state);

// Fills this car's render snapshot (0xFA8 bytes at buf + 0x8): the body pose interpolated between the last
// two physics steps, state flags and gauges, and the four wheels (interpolated hub positions, suspension and
// spin). If a wheel sinks below its contact height, the whole body is lifted by the deepest one.
}  // extern "C"

void CarBody::FillDrawState(u8* buf) {
    RMtx tmp;
    CarDrawState* draw_state = (CarDrawState*)(buf + this->a8);
    memset(draw_state, 0, sizeof(CarDrawState));
    RMtx* pose = &((CarDrawState*)(buf + this->a8))->pose;
    if ((f32)__fabs(gPhysicsTickAlpha - 1.0f) <= __float_epsilon[0]) {
        *pose = this->world;
    } else {
        LerpMtx(&tmp, &this->prev, &this->world, gPhysicsTickAlpha);
        *pose = tmp;
    }
    ((CarDrawState*)pose)->hint = this->hint[0];
    u16 flags = 0;
    if (this->src->IsImpaired()) {
        flags |= 0x40;
    }
    if (!NearZero(this->damage)) {
        flags |= 0x20;
    }
    draw_state->engine_rpm = this->engineRpm;
    draw_state->speedXZ = sqrt(Sq(vel.x) + Sq(vel.z));
    draw_state->steer_amount = this->steerAmount;
    draw_state->drive_throttle = this->drive_throttle;
    draw_state->brake_input = this->brake_input;
    draw_state->drive_brake = this->drive_brake;
    draw_state->gear = GetCarGear(this);
    draw_state->f50 = 100.0f;
    if (lbl_8055E4F5 && this->nAdded == 0) {
        draw_state->blink = (gPhysicsFrame & 4) ? 0.0f : 1.0f;
    } else {
        draw_state->blink = 1.0f;
    }
    draw_state->flags = flags;
    draw_state->vel[0] = this->vel.x;
    draw_state->vel[1] = this->vel.y;
    draw_state->vel[2] = this->vel.z;
    draw_state->speed = this->speed;
    draw_state->overheat = this->overheatTime;
    draw_state->damage[0] = this->squishy ? MaxF(this->damage, 0.01f) : this->damage;
    draw_state->damage[1] = this->display_damage;
    draw_state->damage[2] = this->f2698;
    draw_state->damage_state = this->damage_state;
    f32 turbo_time = this->turboTimeLeft;
    if (Positive(turbo_time)) {
        draw_state->turbo_time_left = turbo_time;
    } else {
        draw_state->turbo_time_left = 0.0f;
    }
    draw_state->heat = this->engineHeat;
    draw_state->model_flags = this->model_flags;
    if (this->brake_input > 0.1f && !(flags & 0x20)) {
        ((u32&)draw_state->model_flags) |= 0x20000000;
    } else {
        ((u32&)draw_state->model_flags) |= 0x10000000;
    }
    draw_state->sway_angle_x = this->sway_angle_x;
    draw_state->sway_angle_y = this->sway_angle_y;
    draw_state->sway_angle_z = this->sway_angle_z;
    f32 sink = 0.0f;
    CarDrawWheel* wheels = draw_state->wheels;
    CbWheel* wheel = this->wheels;
    CarDrawWheel* draw_wheel = wheels;
    for (int i = 0; i < 4; i++) {
        HVec a = *(HVec*)wheel->local;
        a.x -= offset.x;
        a.y -= offset.y;
        a.z -= offset.z;
        HVec b = a;
        a.y = a.y + wheel->slip;
        b.y = b.y + wheel->prevSlip;
        HVec c;
        f32 priorX = b.x;
        const f32 tWheel = gPhysicsTickAlpha;
        const f32 wheelZ = Lerp(b.z, a.z, tWheel);
        const f32 wheelY = Lerp(b.y, a.y, tWheel);
        const f32 wheelX = Lerp(priorX, a.x, tWheel);
        c.x = wheelX;
        c.y = wheelY;
        c.z = wheelZ;
        draw_wheel->pos[0] = c.x;
        draw_wheel->pos[1] = c.y;
        draw_wheel->pos[2] = c.z;
        sink = MaxF(sink, c.y - wheel->v40);
        draw_wheel->ground[0] = wheel->plane.ground[0];
        draw_wheel->ground[1] = wheel->plane.ground[1];
        draw_wheel->ground[2] = wheel->plane.ground[2];
        draw_wheel->normal[0] = wheel->normal[0];
        draw_wheel->normal[1] = wheel->normal[1];
        draw_wheel->normal[2] = wheel->normal[2];
        draw_wheel->slip = wheel->slip;
        draw_wheel->steer = wheel->steer;
        draw_wheel->v18 = wheel->v18;
        draw_wheel->load = wheel->load;
        draw_wheel->spin = wheel->spin + 0.016683351f * (wheel->load * (gPhysicsTickAlpha - 1.0f));
        draw_wheel->comp = wheel->comp;
        draw_wheel->nRight = wheel->plane.nRight;
        draw_wheel->nFwd = wheel->plane.nFwd;
        draw_wheel->v10 = wheel->v10;
        draw_wheel->f48[0] = 0.0f;
        draw_wheel->f48[3] = 0.0f;
        draw_wheel->f48[2] = 0.0f;
        draw_wheel->f48[1] = 0.0f;
        draw_wheel->f48[4] = 0.0f;
        draw_wheel->f48[5] = 0.0f;
        draw_wheel->flags = wheel->flags;
        draw_wheel->grounded = wheel->grounded;
        draw_wheel->groundH = wheel->groundH;
        wheel++;
        draw_wheel++;
    }
    draw_state->lapDist = this->src->Ideal()->travel;
    draw_state->f2CC = this->f26CC;
    draw_state->scale = this->scale;
    draw_state->placement_serial = this->placement_serial;
    UpdateCarDamageModel(this, draw_state);
    if (sink > 0.01f) {
        draw_state->pose.pos.x = draw_state->pose.pos.x + draw_state->pose.rot.y.x * sink;
        draw_state->pose.pos.y = draw_state->pose.pos.y + draw_state->pose.rot.y.y * sink;
        draw_state->pose.pos.z = draw_state->pose.pos.z + draw_state->pose.rot.y.z * sink;
        for (int i = 0; i < 4; i++) {
            wheels->pos[1] = MaxF(wheels->pos[1] - sink, -In(24.0f));
            wheels++;
        }
        CarDrawPoint* draw_point = draw_state->points;
        for (int i = 0; i < draw_state->nPoints; i++) {
            draw_point->pos[0] = draw_point->pos[0] + draw_state->pose.rot.y.x * sink;
            draw_point->pos[1] = draw_point->pos[1] + draw_state->pose.rot.y.y * sink;
            draw_point->pos[2] = draw_point->pos[2] + draw_state->pose.rot.y.z * sink;
            draw_point++;
        }
    }
    if (mesh) {
        FillCarFlappingParts(this, draw_state);
    } else {
        draw_state->nMeshPoints = 0;
    }
}

extern "C" {

// A rotation of plain row vectors, copied row by row.
struct HRot {
    HRot(const HRot& o) : rows0(o.rows0), rows1(o.rows1), rows2(o.rows2) {}
    HVec rows0, rows1, rows2;
};

// A frame: rotation rows, then the position.
struct HFrame {
    HFrame(const HRot& r) : rot(r) {}
    HRot rot;
    HVec pos;
};


void ApplyCarImpactDamage(CarBody* p, const HVec* imp, const HVec* at, int a, s32 id, int kind, u8* other, int c);

// Collision response: scales the impulse `imp` at the world point `at` by the mass ratio of the two cars
// for a car-on-car hit (and drops it when this car is the heavier one hit from the front), by the body
// stiffness otherwise, and passes it on in centre-of-mass space when it is large enough.
/* Real member body (2026-11-23): the descriptor parameter is used directly, `this` until the chassis node is found, the
   byte view p after it (numfit: p is numbered after table/chassis), and the name string as (char*)this + 0x234 at each use. */
void OnImpulse__7CarBodyFPC5RVec3PC5RVec3iPvPv(CarBody* car, const HVec* imp, const HVec* at, int kind, u8* other, int c) {
    ClearCarStuck(car);
    f32 mag = PSVECMag(imp);
    int carHit = other && kind == 0x6D;
    f32 scale = 1.0f;
    s32 otherId = -1;
    if (kind == 0x6D && other) {
        u32 t = ((CarBody*)other)->type;
        if (t == 'CAR ' || t == 'PCAR' || t == 'ACAR' || t == 'NCAR' || t == 'TRLR') {
            otherId = ((CarBody*)other)->index;
            HVec dir = *imp;
            if (mag > 0.1f) {
                PSVECNormalize(&dir, &dir);
            }
            f32 car_speed = AbsD(PSVECDotProduct(&dir, &car->vel));
            f32 other_speed = __fabs(PSVECDotProduct(&dir, &((CarBody*)other)->vel));
            f32 speed_delta = other_speed - car_speed;
            if (speed_delta > Mph(15.0f) && other_speed > 1.5f * car_speed) {
                scale = MinF(other_speed / MaxF(car_speed, 0.001f), 5.0f);
            } else if (speed_delta < -Mph(15.0f) && car_speed > 1.5f * other_speed) {
                scale = MaxF(other_speed / MaxF(car_speed, 0.001f), 0.2f);
                HVec local;
                local.x = at->x - car->world.pos.x;
                local.y = at->y - car->world.pos.y;
                local.z = at->z - car->world.pos.z;
                f32 x = Dot3(local.x, car->world.rot.x.x, local.y, car->world.rot.x.y, local.z, car->world.rot.x.z);
                f32 y = Dot3(local.x, car->world.rot.y.x, local.y, car->world.rot.y.y, local.z, car->world.rot.y.z);
                f32 z = Dot3(local.x, car->world.rot.z.x, local.y, car->world.rot.z.y, local.z, car->world.rot.z.z);
                local.x = x;
                local.y = y;
                local.z = z;
                if (local.z < -In(20.0f) && PSVECDotProduct(imp, &car->world.rot.z) > 0.0f) {
                    scale = 0.0f;
                }
            }
        }
    } else if (kind == 0x6E && !other) {
    } else if (kind == 0x70 && other) {
        u32 t = ((CarBody*)other)->type;
        if (t == 'CAR ' || t == 'PCAR' || t == 'ACAR' || t == 'NCAR') {
            otherId = ((CarBody*)other)->index;
        }
    }
    HVec hit = *imp;
    f32 k = car->damage_factor;
    if (carHit) {
        k *= scale;
    } else if (kind != 0x70) {
        k *= 0.4f * car->f318;
    } else {
        k *= 7.0f;
    }
    if (!(GetPhysicsRaceOpts()->type & 0x4000)) {
        k *= 10.0f;
    }
    f32 force = mag * k;
    hit.x *= k;
    hit.y *= k;
    hit.z *= k;
    if (force > 741.6667f) {
        const HRot* rot = (const HRot*)&car->mtx;
        const HVec* org = &car->mtx.pos;
        const HVec* com = &car->offset;
        HFrame fr(*rot);
        if (&fr.pos == com) {
            f32 x = Dot3(com->x, rot->rows0.x, com->y, rot->rows1.x, com->z, rot->rows2.x);
            f32 y = Dot3(com->x, rot->rows0.y, com->y, rot->rows1.y, com->z, rot->rows2.y);
            f32 z = Dot3(com->x, rot->rows0.z, com->y, rot->rows1.z, com->z, rot->rows2.z);
            fr.pos.x = x;
            fr.pos.y = y;
            fr.pos.z = z;
        } else {
            fr.pos.x = Dot3(com->x, rot->rows0.x, com->y, rot->rows1.x, com->z, rot->rows2.x);
            fr.pos.y = Dot3(com->x, rot->rows0.y, com->y, rot->rows1.y, com->z, rot->rows2.y);
            fr.pos.z = Dot3(com->x, rot->rows0.z, com->y, rot->rows1.z, com->z, rot->rows2.z);
        }
        fr.pos.x += org->x;
        fr.pos.y += org->y;
        fr.pos.z += org->z;
        // The hit point in the frame: struct-lane deltas, named Dot3 results copied back (the same shape as the
        // car-on-car local point above).
        HVec local_point;
        local_point.x = at->x - fr.pos.x;
        local_point.y = at->y - fr.pos.y;
        local_point.z = at->z - fr.pos.z;
        f32 x = Dot3(local_point.x, fr.rot.rows0.x, local_point.y, fr.rot.rows0.y, local_point.z, fr.rot.rows0.z);
        f32 y = Dot3(local_point.x, fr.rot.rows1.x, local_point.y, fr.rot.rows1.y, local_point.z, fr.rot.rows1.z);
        f32 z = Dot3(local_point.x, fr.rot.rows2.x, local_point.y, fr.rot.rows2.y, local_point.z, fr.rot.rows2.z);
        local_point.x = x;
        local_point.y = y;
        local_point.z = z;
        HVec local_impulse;
        if (&local_impulse == &hit) {
            f32 x = Dot3(hit.x, fr.rot.rows0.x, hit.y, fr.rot.rows0.y, hit.z, fr.rot.rows0.z);
            f32 y = Dot3(hit.x, fr.rot.rows1.x, hit.y, fr.rot.rows1.y, hit.z, fr.rot.rows1.z);
            f32 z = Dot3(hit.x, fr.rot.rows2.x, hit.y, fr.rot.rows2.y, hit.z, fr.rot.rows2.z);
            local_impulse.x = x;
            local_impulse.y = y;
            local_impulse.z = z;
        } else {
            local_impulse.x = Dot3(hit.x, fr.rot.rows0.x, hit.y, fr.rot.rows0.y, hit.z, fr.rot.rows0.z);
            local_impulse.y = Dot3(hit.x, fr.rot.rows1.x, hit.y, fr.rot.rows1.y, hit.z, fr.rot.rows1.z);
            local_impulse.z = Dot3(hit.x, fr.rot.rows2.x, hit.y, fr.rot.rows2.y, hit.z, fr.rot.rows2.z);
        }
        ApplyCarImpactDamage(car, &local_impulse, &local_point, 0, otherId, kind, other, c);
    }
}

int CanCarBeDamaged(CarBody* car) {
    if (car->type != 'TRLR') {
        DState* o = car->src->State();
        if (o && (o->mode == 1 || o->mode == 3)) {
            return 0;
        }
    }
    return GetGameMode()->sCC(car->index);
}


void ClearCarStuck(CarBody* car) {
    if (car->stuck) {
        car->stuck = 0;
        SetMassListFlag(car->index, 0);
    }
    car->stuckTime = 0.0f;
}

// A collision shape of the body (slots at 0x14, count at 0x24).
class CbShape {
public:
    virtual ~CbShape(void);  // 0x08 (a CollShape: slot 0 is __dt__9CollShape)
    virtual void v0C(void);
    virtual void v10(void);
    virtual void v14(void);
    virtual void v18(void);
    virtual void v1C(void);
    virtual void v20(void);
    virtual void v24(void);
    virtual void v28(void);
    virtual void v2C(void);
    virtual void v30(void);
    virtual void v34(void);
    virtual void v38(void);
    virtual void v3C(void);
    virtual void v40(void);
    virtual void v44(void);
    virtual void Reset(void);  // 0x48
};

struct CbShapeList {
    u8 pad[0x14];
    CbShape* shapes[4];  // offset 0x14
};

static inline CbShape* ShapeAt(CarBody* car, int shape_index) {
    if (shape_index >= 0 && shape_index < car->nAdded) {
        return ((CbShapeList*)car)->shapes[shape_index];
    }
    return 0;
}

// A 3x4 frame: rotation rows, then the position.


f32 fn_801E9DD0(s16* surface, f32 x, f32 z);
void ResetMassListCar(s32 car, RMtx* frame, f32 a);
void ResetCarLineFollowers(s32 car, s32 reset, void* start);
void StartCameraTransition(CarBody* car);
void BuildSpringSystem(CarBody* car);

// Puts the car down at `s` (a frame for the body origin, the velocity at 0x30, the start point at
// 0x3C and the surface at 0x40) at rest: clears the impulses, wheel loads and gear state.
/* Real member body (2026-11-23): the descriptor parameter is used directly, `this` until the chassis node is found, the
   byte view p after it (numfit: p is numbered after table/chassis), and the name string as (char*)this + 0x234 at each use. */
void SetState__7CarBodyFPC9BodyState(CarBody* car, const BodyState* state) {
    RMtx frame;
    RVec3 off;
    RVec3 rotated;
    car->force.x = 0.0f;
    car->force.y = 0.0f;
    car->force.z = 0.0f;
    car->torque.x = 0.0f;
    car->torque.y = 0.0f;
    car->torque.z = 0.0f;
    car->ClearImpulses();
    ClearCarStuck(car);
    frame = state->mtx;
    TScale(&off, &car->offset, -1.0f);
    MulVecM(&rotated, &off, &frame.rot);
    frame.pos.x = frame.pos.x + rotated.x;
    frame.pos.y = frame.pos.y + rotated.y;
    frame.pos.z = frame.pos.z + rotated.z;
    car->mtx = frame;
    car->Transform();
    f32 vz;
    f32 vy;
    f32 vx;
    vx = state->vel.x;
    vy = state->vel.y;
    vz = state->vel.z;
    car->block.vel[0] = vx;
    car->block.vel[1] = vy;
    car->block.vel[2] = vz;
    car->vel.x = vx;
    car->vel.y = vy;
    car->vel.z = vz;
    car->avel.x = 0.0f;
    car->avel.y = 0.0f;
    car->avel.z = 0.0f;
    car->forwardSpeed = car->f25CC = PSVECDotProduct(&car->vel, &car->mtx.rot.z);
    car->air_speed = car->speed = PSVECMag(&car->vel);
    car->accel.x = 0.0f;
    car->accel.y = 0.0f;
    car->accel.z = 0.0f;
    car->push.x = 0.0f;
    car->push.y = 0.0f;
    car->push.z = 0.0f;
    *car->hint = ((BodyState*)state)->hint;
    fn_801E9DD0(car->hint, frame.pos.x, frame.pos.z);
    gCarGears[car->index].Clear(car->index);
    f32 speed = car->f25CC;
    ResetMassListCar(car->index, &frame, speed);
    ResetCarLineFollowers(car->index, 0, (void*)((BodyState*)state)->a3C);
    for (int i = 0; i < car->nAdded; i++) {
        ShapeAt(car, i)->Reset();
    }
    for (int w = 0; w < 4; w++) {
        car->wheels[w].load = 0.0f;
        car->wheels[w].comp = 0.0f;
    }
    BuildSpringSystem(car);
    car->f2638 = 0;
    car->f2628 = 0.0f;
    car->f262C = 0.0f;
    car->f2640 = 0;
    car->placement_serial++;
    StartCameraTransition(car);
}

// CollShape::vf48 (empty; slot 0x48 of the sphcoll shape tables), by its linker name: carbody only forward-declares CollShape.
extern "C" void vf48__9CollShapeFv(void) {}

void MarkCarPlacementTime(CarBody* car) { car->f26D8 = gPhysicsTime; }

void StartCarDriveBoost(CarBody* car, f32 duration) {
    car->driveBoostActive = 1;
    f32 m = car->f2CC * fn_80181AEC();
    car->boostTime = car->setupA.jbTime * (Lerp(m, driveTune.v[0], duration));
}

int HasCarReachedJumpAirTime(CarBody* car) { return car->airTime > driveTune.v[1]; }

void StartCarTurbo(CarBody* car) {
    if (!IsCarFinished(car->index)) {
        car->turboTimeLeft = gTurboTimes.a;
        ((CarSoundBase*)car->car_sound)->vf38();
    }
}

void fn_8018A174(CarBody* car) { car->f2650 = 4.0f; }

}  // extern "C"


extern CarElem* gCarElems;  // carelem.cpp: one per car

extern "C" {
void RestoreDamageState(CarBody* car, const CarState* q);
void RestoreCarDamage(CarBody* car);
void ApplyCarSetupToPhysics(s32 id, u8* mass);

// Re-applies the tuned body setup (mass, inertia, elements, gearing) after a change.
/* Helper name unproven: unused, so MWCC drops it but keeps its string. */
static void KickReport(int id, f32 mph, f32 terr) {
    DebugPrint("%d: terrain morph pants-kick: %.2f MPH, terr %.2f MPH", id, mph, terr);
}

void ApplyCarSetup(CarBody* car) {
    if (car->state_block) {
        CopyCarStateBlock(car->state_block, &car->state);
        RestoreDamageState(car, &car->state);
        if (car->state.damage_state < 9 && car->src->IsImpaired()) {
            DebugPrint("car: unimpairing car %d", car->index);
            car->src->ClearImpaired();
            RestoreCarDamage(car);
        }
    }
    car->offset.x = car->setupA.modelOffset.x;
    car->offset.y = car->setupA.modelOffset.y;
    car->offset.z = car->setupA.modelOffset.z;
    car->CollVolume::PostUpdate();
    car->SetMass(car->setupA.mass / 0.4545f, car->setupA.mx / (0.4545f * 0.305f * 0.305f), car->setupA.my / (0.4545f * 0.305f * 0.305f),
                             car->setupA.mz / (0.4545f * 0.305f * 0.305f));
    car->mass = car->setupA.mass;
    car->invMass = 1.0f / car->setupA.mass;
    ApplyCarSetupToPhysics(car->index, (u8*)&car->setupA);
    gCarElems[car->index].Fetch(car->index);
    gCarGears[car->index].Fetch(car->index);
}


// Physics tuning sliders: a sink taking (label, value, units, min, max, step).
struct TuneSink {
    virtual void Add(const char* name, void* value, const char* units, float lo, float hi, float step);
};


// Registers the body's tunables (mass, moments, power, geometry, springs, damping, tires) with a tuning menu.
void AddCarTuningEntries(CarBody* car, TuneSink* tune_sink) {
    CbSetup* body = &car->setupA;
    const char* meters = " m";
    const char* kilograms = " kg";
    const char* inertia_units = " kg m2";
    const char* spring_units = " N/m";
    const char* damping_units = " N-s/m";
    tune_sink->Add("Mass", &body->mass, kilograms, 100.0f, 5000.0f, 50.0f);
    tune_sink->Add("Yaw Moment", &body->my, inertia_units, 100.0f, 50000.0f, 50.0f);
    tune_sink->Add("Pitch Moment", &body->mx, inertia_units, 100.0f, 50000.0f, 50.0f);
    tune_sink->Add("Roll Moment", &body->mz, inertia_units, 100.0f, 50000.0f, 50.0f);
    tune_sink->Add("Engine Power", &car->engine_power_factor, "", 0.1f, 3.0f, 0.05f);
    tune_sink->Add("Final Drive", &body->finalDrive, "", 0.5f, 6.0f, 0.05f);
    tune_sink->Add("Speed Limiter", &car->speed_limit, " m/s", 10.0f, 200.0f, 1.0f);
    tune_sink->Add("Wheelbase", &body->wheelbase, meters, 0.1f, 5.0f, 0.01f);
    tune_sink->Add("Front Track", &body->ftrack, meters, 0.1f, 5.0f, 0.01f);
    tune_sink->Add("Rear Track", &body->rtrack, meters, 0.1f, 5.0f, 0.01f);
    tune_sink->Add("CG Height", &body->collideCmHeight, meters, -1.0f, 1.0f, 0.01f);
    tune_sink->Add("Front Height", &body->wheels[0].rideHeight, meters, 0.0f, 1.0f, 0.01f);
    tune_sink->Add("Rear Height", &body->wheels[2].rideHeight, meters, 0.0f, 1.0f, 0.01f);
    tune_sink->Add("Front Springs", &body->wheels[0].spring, spring_units, 1000.0f, 50000.0f, 500.0f);
    tune_sink->Add("Rear Springs", &body->wheels[2].spring, spring_units, 1000.0f, 50000.0f, 500.0f);
    tune_sink->Add("Front Damping", &body->wheels[0].rebound, damping_units, 500.0f, 10000.0f, 50.0f);
    tune_sink->Add("Rear Damping", &body->wheels[2].rebound, damping_units, 500.0f, 10000.0f, 50.0f);
    tune_sink->Add("Tire Grip", &body->grip, " G", 0.1f, 3.0f, 0.1f);
    tune_sink->Add("Tire Slip", &body->slip, "", 0.1f, 6.0f, 0.1f);
}

void LoadCarBodyMesh(CarBody* car, const CarDesc* cfg) {
    if (cfg->part[0]) {
        CarMesh* m = LoadCarMesh(cfg->part);
        car->mesh = m;
        if (m->nVerts > 0) {
            car->body_particle_system = (u8*)CreatePSysObjFromDesc(m);
        } else {
            car->body_particle_system = 0;
        }
        s32 n = car->mesh->nAerials;
        if (n > 0) {
            car->aerialSys = (u8*)CreatePSysObj(n * 2, n, n);
        } else {
            car->aerialSys = 0;
        }
    } else {
        car->mesh = 0;
        car->body_particle_system = 0;
        car->aerialSys = 0;
    }
}

void FreeCarFlappingParts(CarBody* car) {
    if (car->aerialSys) {
        DeletePSysObj(car->aerialSys);
    }
    if (car->body_particle_system) {
        DeletePSysObj(car->body_particle_system);
    }
    if (car->mesh) {
        ReleaseCarMesh(car->mesh);
    }
}

}  // extern "C"

// The spring system descriptors (ppsys.cpp).
struct SprPos {
    f32 v[3];
};

struct SprVert {
    SprPos pos;  // offset 0x0
    f32 w34;     // offset 0xC
    f32 w30;     // offset 0x10
};

struct SprEdge {
    s32 a;      // offset 0x0
    s32 b;      // offset 0x4
    f32 extra;  // offset 0x8
    f32 stiff;  // offset 0xC
};

struct SprPin {
    s32 idx;          // offset 0x0
    const u8* mtx;    // offset 0x4
    const f32* at;    // offset 0x8
};

extern "C" {
void InitPSys(u8* sys, int nv, const SprVert* v, int ne, const SprEdge* e, int np, const SprPin* pins);
void InitPSysFromDesc(u8* sys, const CarMesh* desc, void* owner);
}


extern "C" {

// Builds the body's spring system: per attachment point a pinned particle and a free one, joined by an edge.
void BuildSpringSystem(CarBody* car) {
    if (car->body_particle_system) {
        InitPSysFromDesc(car->body_particle_system, car->mesh, (u8*)&car->world);
    }
    if (car->aerialSys) {
        SprVert verts[8];
        SprEdge edges[4];
        SprPin pins[4];
        int n = car->mesh->nAerials;
        int pin_count = car->mesh->nAerials;  // edge count read on its own (retail keeps it in r8 across the loop)
        int vertex_count = n * 2;
        for (int i = 0; i < car->mesh->nAerials; i++) {
            const RVec3& pos = car->world.pos;
            // indexed (not through a SprVert* local): the copy then re-rounds w34/w30 (retail frsp f3,f5 / f2,f4)
            verts[i * 2].pos.v[0] = pos.x;
            verts[i * 2].pos.v[1] = pos.y;
            verts[i * 2].pos.v[2] = pos.z;
            verts[i * 2].w34 = 1.0f;
            verts[i * 2].w30 = 0.5f;
            verts[i * 2 + 1] = verts[i * 2];
            edges[i].a = i * 2;
            edges[i].b = i * 2 + 1;
            edges[i].extra = 0.0f;
            edges[i].stiff = 1.0f - car->mesh->aerials[i].unkA8;
            pins[i].idx = i * 2;
            pins[i].mtx = (u8*)&car->world;
            pins[i].at = 0;
        }
        InitPSys(car->aerialSys, vertex_count, verts, n, edges, pin_count, pins);
    }
}

}  // extern "C"

extern "C" {

// Feeds the flapping parts (flags/aerials at 0x26C4/0x26C8) their wind and motion input.
void UpdateFlappingParts(CarBody* car) {
    RVec3 gravity(0.0f, -10000.0f, 0.0f);
    RVec3 up(0.0f, 1.0f, 0.0f);
    RVec3 zero(0.0f, 0.0f, 0.0f);
    if (car->body_particle_system) {
        f32 t = gPhysicsTime;
        RVec3 wind(1681.65f * (fmodf(t, 0.16f) - 0.08f), 1954.35f * (fmodf(t, 0.14f) - 0.07f),
                  1363.5f * (fmodf(t, 0.2f) - 0.1f));
        StepPSysWithForce((PSys*)car->body_particle_system, gravity, up, wind, zero);
    }
    if (car->aerialSys) {
        RVec3 v;
        TScale(&v, &car->vel, -227.25f);
        StepPSysWithForce((PSys*)car->aerialSys, gravity, up, v, zero);
    }
}

void GetPSysParticles(u8* sim, s32* n, RVec3** pos, RVec3** old);
void GetMassListCx(s32 car, u8** out);


// v in the frame's own space.
static inline void ToBody(const RMtx& frame, RVec3* o, const RVec3* v) {
    o->x = v->x - frame.pos.x;
    o->y = v->y - frame.pos.y;
    o->z = v->z - frame.pos.z;
    f32 x = Dot3(o->x, frame.rot.x.x, o->y, frame.rot.x.y, o->z, frame.rot.x.z);
    f32 y = Dot3(o->x, frame.rot.y.x, o->y, frame.rot.y.y, o->z, frame.rot.y.z);
    f32 z = Dot3(o->x, frame.rot.z.x, o->y, frame.rot.z.y, o->z, frame.rot.z.z);
    o->x = x;
    o->y = y;
    o->z = z;
}

// Copies the flapping parts' simulated points (0x26C4 flag, 0x26C8 aerial) into the car model's point
// list `m` (0xE24) in body space, then pins the four wheel points at the suspension heights.
void FillCarFlappingParts(CarBody* car, CarDrawState* draw_state) {
    if (car->body_particle_system) {
        RVec3* pos = 0;
        RVec3* old = 0;
        s32 n = 0;
        GetPSysParticles(car->body_particle_system, &n, &pos, &old);
        for (int i = 0; i < car->mesh->count; i++) {
            CarMesh* d = car->mesh;
            const RMtx& world = car->world;
            ToBody(world, draw_state->meshPoints + (d->first + i), &pos[d->vert[i]]);
        }
    }
    if (car->aerialSys) {
        RVec3* pos = 0;
        RVec3* old = 0;
        s32 n = 0;
        GetPSysParticles(car->aerialSys, &n, &pos, &old);
        for (int i = 0; i < car->mesh->nAerials; i++) {
            CarMesh* d = car->mesh;
            const RMtx& world = car->world;
            ToBody(world, draw_state->meshPoints + d->aerials[i].point, &pos[i * 2 + 1]);
        }
    }
    CbSolCross* x = 0;
    GetMassListCx(car->index, (u8**)&x);
    CbVec4 h(x->v70);
    for (int i = 0; i < sizeof(h) / sizeof(f32); i++) {
        f32 y = car->suspension_y_offset + (draw_state->wheels[i].pos[1] + h[i]);
        RVec3* o = &draw_state->meshPoints[car->mesh->wheelPoint[i]];
        o->Set(0.0f, y, 0.0f);
    }
    draw_state->nMeshPoints = car->mesh->nPoints;
}

void SetCarSteering(CarBody* car, f32 steer) { car->steerInput = steer; }

void SetCarSteerInput(CarBody* car, f32 steer) { car->steerInput = steer; }

void SetCarThrottle(CarBody* car, f32 throttle) { car->throttleInput = throttle; }

void SetCarBrake(CarBody* car, f32 brake) { car->brake_input = brake; }

void SetCarClutchEngagement(CarBody* car, f32 engagement) { car->f25E8 = engagement; }

void SetCarHandbrake(CarBody* car, f32 handbrake) { car->handbrake_input = handbrake; }

void RequestCarGear(CarBody* car, s32 gear) { gCarGears[car->index].request = gear; }

void fn_8018ADEC(CarBody* car) { gCarGears[car->index].request = -10; }

void fn_8018AE08(CarBody* car) { gCarGears[car->index].request = -10; }

void SetCarBoostHeld(CarBody* car, u8 v) { car->boostHeld = v; }

void SetCarPitchInput(CarBody* car, f32 pitch) { car->pitchInput = pitch; }

void SetCarRollInput(CarBody* car, f32 roll) { car->rollInput = roll; }

f32 fn_8018AE3C(CarBody*) { return 0.0f; }

f32 fn_8018AE44(CarBody*) { return 0.0f; }

f32 fn_8018AE4C(CarBody*) { return 0.0f; }

f32 fn_8018AE54(CarBody*) { return 0.0f; }

// Shared body-tuning block (lbl_80434990), built on first use.
struct BodyTune {
    BodyTune(void) {}
    u8 data[0x10];
};

BodyTune* fn_8018AE5C(CarBody*) {
    static BodyTune s;
    return &s;
}

f32 GetTreeHitImpulseScale(CarBody* car) {
    if (GetPhysicsRaceOpts()->type == kEventCrush) {
        return 0.15f;
    }
    if (Positive(car->turboTimeLeft)) {
        return 0.15f;
    }
    if (car->mass > Lb(3000.0f)) {
        return 0.15f;
    }
    return 0.5f;
}

}  // extern "C"

void CarBody::vf58(void) {
    }


static inline void SetVec4(CbSolVec* o, CVec4 v) {
    o->x = v.x;
    o->y = v.y;
    o->z = v.z;
    o->w = v.w;
}

extern "C" {
s32* GetWeatherDef(void);
void GetMassListCx(s32 car, u8** out);
void StartCarWipers(CarBody* car);

// Puts the car back in one piece: restores the saved damage state (the alternate copy when IsReplayPlaying says so),
// clears the wheels' detached flags and resets the matching cross-link state.
// Clears a wheel's detached flag and returns its saved load. /* Helper name unproven */
static inline f32 CbReattach(CbWheel* w) {
    w->flags &= ~8;
    return w->radius;
}
void RestoreCarDamage(CarBody* car) {
    RestoreDamageState(car, !IsReplayPlaying() ? &car->state : &car->saved);
    CVec4 load;
    for (int i = 0; i < 4; i++) {
        (&load.x)[i] = CbReattach(&car->wheels[i]);
    }
    CbSolCross* x;
    GetMassListCx(car->index, (u8**)&x);
    SetVec4(&x->v70, load);
    SetVec4(&x->v130, CVec4(0.0f, 0.0f, 0.0f, 0.0f));
    SetVec4(&x->v140, CVec4(0.0f, 0.0f, 0.0f, 0.0f));
    if (car->damaged_wheel >= 0) {
        car->damaged_wheel = -1;
    }
    car->f1E40 = 0;
    if (*GetWeatherDef() == 1) {
        StartCarWipers(car);
    }
    car->f2650 = 0.0f;
    car->stallTime = 0.0f;
    car->timeInWater = 0.0f;
}

s32 GetCarGear(CarBody* body) { return gCarGears[body->index].gear; }

u32 GetCarGearCount(CarBody* car) { return gCarGears[car->index].count; }

}  // extern "C"

void CarBody::OnHit(const RVec3* a, const RVec3* b, int c, void* d) {
    RigidBody::OnHit(a, b, c, d);
    last_hit_time = gPhysicsTime;
}

extern "C" {

void SetCarLink(CarBody* car, u32 v) { car->link = v; }

// A car's network/replay state packet (quantized).
struct CbPacket {
    u8 pad0[0x8];
    u8 x[4];       // 0x08 position x (unaligned f32)
    u8 pad0C[0x4];
    u8 z[4];       // 0x10 position z
    u8 pad14[0xC];
    u16 rpm;       // 0x20
    u8 steer;      // 0x22
    u8 throttle;   // 0x23
    u8 brake;      // 0x24
    s8 gear;       // 0x25
    u8 wheel[4][5];  // 0x26 per wheel: spin, slip, suspension, skid, flags
    u16 flags;     // 0x3A
    u8 boost;      // 0x3C
    u8 pad3D[3];
    s32 ilpos;       // 0x40
};

// A quantized value v (0..q) back to lo..hi.
static inline f32 PkUnpack(u32 v, f32 q, f32 lo, f32 hi) { return LerpRange(0.0f, q, lo, hi, v); }

static inline void PkCopy(void* dst, const void* src, int n) {
    u8* dst_byte = (u8*)dst;
    const u8* src_byte = (const u8*)src;
    while (--n >= 0) {
        *dst_byte++ = *src_byte++;
    }
}

void SetCarThrottle(CarBody* car, f32 throttle);
void SetCarBrake(CarBody* car, f32 brake);
f32 fn_801E9DD0(s16* surface, f32 x, f32 z);

// CarBody::ApplyPackets: applies a state packet interpolated between `cur` and `prev` (t = 0 is cur): the rigid body
// part, engine speed, steering, pedals, gear and the four wheels (suspension, spin with 2 pi wrap, slip, skid,
// flags), then the ground lookup at prev's position. Both sizes read are 0x44 bytes.
/* Real member body (2026-11-23): the descriptor parameter is used directly, `this` until the chassis node is found, the
   byte view p after it (numfit: p is numbered after table/chassis), and the name string as (char*)this + 0x234 at each use. */
void ApplyPackets__7CarBodyFfP7RPacketPC7RPacketPlPl(CarBody* car, f32 t, const CbPacket* cur, const CbPacket* prev, s32* cur_size, s32* prev_size) {
    int teleport = (prev->flags >> 9) & 1;
    if (teleport) {
        car->RigidBody::ApplyPackets(t, (RPacket*)cur, (const RPacket*)cur, cur_size, prev_size);
    } else {
        car->RigidBody::ApplyPackets(t, (RPacket*)cur, (const RPacket*)prev, cur_size, prev_size);
    }
    car->speed = car->f25CC = car->forwardSpeed = PSVECMag(&car->vel);
    f32 v0 = PkUnpack(prev->rpm, 65535.0f, -2000.0f, 12000.0f);
    f32 v1 = PkUnpack(cur->rpm, 65535.0f, -2000.0f, 12000.0f);
    car->engineRpm = Lerp(v1, v0, t);
    v0 = PkUnpack(prev->steer, 255.0f, -1.2f, 1.2f);
    v1 = PkUnpack(cur->steer, 255.0f, -1.2f, 1.2f);
    car->steerInput = car->steerAmount = Lerp(v1, v0, t);
    if (cur->boost) {
        f32 boost;
        if (teleport) {
            boost = PkUnpack(cur->boost, 255.0f, 0.0f, 1.0f);
        } else {
            v0 = PkUnpack(prev->boost, 255.0f, 0.0f, 1.0f);
            v1 = PkUnpack(cur->boost, 255.0f, 0.0f, 1.0f);
            boost = Lerp(v1, v0, t);
        }
    }
    f32 steer = car->steerAmount * car->wheel_lock;
    car->wheels[2].steer = 0.0f;
    car->wheels[3].steer = 0.0f;
    car->drive_brake = 1.0f;
    car->wheels[1].steer = car->wheels[0].steer = steer;
    car->f25E8 = 1.0f;
    v0 = PkUnpack(prev->throttle, 255.0f, 0.0f, 1.0f);
    v1 = PkUnpack(cur->throttle, 255.0f, 0.0f, 1.0f);
    SetCarThrottle(car, Lerp(v1, v0, t));
    v0 = PkUnpack(prev->brake, 255.0f, 0.0f, 1.0f);
    v1 = PkUnpack(cur->brake, 255.0f, 0.0f, 1.0f);
    SetCarBrake(car, Lerp(v1, v0, t));
    car->a4 = cur->flags | prev->flags;
    car->boostHeld = (cur->flags >> 8) & 1;
    CbWheel* w = car->wheels;
    const u8* cur_wheel = cur->wheel[0];
    const u8* prev_wheel = prev->wheel[0];
    for (int i = 0; i < 4; i++) {
        f32 s0 = PkUnpack(prev_wheel[2], 255.0f, 0.0f, 2.0f);
        f32 s1 = PkUnpack(cur_wheel[2], 255.0f, 0.0f, 2.0f);
        w->prevSlip = w->slip = Lerp(s1, s0, t);
        f32 a0;
        f32 a1 = PkUnpack(cur_wheel[0], 255.0f, -6.2831855f, 6.2831855f);
        a0 = PkUnpack(prev_wheel[0], 255.0f, -6.2831855f, 6.2831855f);
        if (a0 > a1) {
            if (a0 - a1 > 3.1415927f) {
                a1 += 6.2831855f;
            }
        } else if (a1 - a0 > 3.1415927f) {
            a0 += 6.2831855f;
        }
        w->spin = Lerp(a1, a0, t);
        f32 l1;
        f32 l0 = PkUnpack(prev_wheel[1], 255.0f, -100.0f, 100.0f);
        l1 = PkUnpack(cur_wheel[1], 255.0f, -100.0f, 100.0f);
        w->load = Lerp(l1, l0, t);
        f32 k0 = PkUnpack(prev_wheel[3], 255.0f, 0.0f, 10.0f);
        f32 k1 = PkUnpack(cur_wheel[3], 255.0f, 0.0f, 10.0f);
        u8 wheel_flags = cur_wheel[4];
        w->comp = Lerp(k1, k0, t);
        w->flags = wheel_flags;
        w->sound = 1;
        w->grounded = wheel_flags & 1;
        w++;
        cur_wheel += 5;
        prev_wheel += 5;
    }
    CarGear* rec = &gCarGears[car->index];
    rec->gear = cur->gear;
    rec->request = cur->gear;
    car->ilpos = cur->ilpos;
    *prev_size = 0x44;
    *cur_size = 0x44;
    f32 x, z;
    PkCopy(&x, prev->x, 4);
    PkCopy(&z, prev->z, 4);
    fn_801E9DD0((s16*)&car->hint, x, z);
}

}  // extern "C"


// Quantises x from [lo, hi] to 0..range (rounded).
static inline int Pack(f32 x, f32 lo, f32 hi, f32 range) {
    return (int)(0.5f + Lerp(0.0f, range, MaxF(MinF(1.0f, (x - lo) / (hi - lo)), 0.0f)));
}

extern "C" {
u32 GetAbsoluteIlpos(LineFollower* follower, const ILPos* pos);

// Writes the car's state into a network/replay packet: engine and control values, then per wheel
// (steer angle, suspension, spin, slip) and its contact flags.
}  // extern "C"

s32 CarBody::FillPacket(RPacket* pk_) {
    CbPacket* pk = (CbPacket*)pk_;
    RigidBody::FillPacket(pk_);
    pk->rpm = Pack(this->engineRpm, -2000.0f, 12000.0f, 65535.0f);
    pk->steer = Pack(this->steerAmount, -1.2f, 1.2f, 255.0f);
    pk->throttle = Pack(this->drive_throttle, 0.0f, 1.0f, 255.0f);
    const int control = Pack(this->brake_input, 0.0f, 1.0f, 255.0f);
    pk->brake = control;
    f32 k = 1.0f;
    const int variation = (int)(0.5f + Lerp(0.0f, 255.0f, k));
    pk->boost = variation;
    IdealFollower* follower = this->src->Ideal();
    pk->ilpos = GetAbsoluteIlpos(follower, &follower->il);
    if (pk->boost == 0) {
        pk->boost = 1;
    }
    pk->flags = this->a4;
    pk->gear = gCarGears[this->index].gear;
    CbWheel* w = wheels;
    u8* out = pk->wheel[0];
    for (int i = 0; i < 4; i++) {
        u32 flags = w->flags;
        if (w->grounded) {
            flags |= 1;
        }
        out[2] = Pack(w->slip, 0.0f, 2.0f, 255.0f);
        out[0] = Pack(w->spin, -6.2831855f, 6.2831855f, 255.0f);
        out[1] = Pack(w->load, -100.0f, 100.0f, 255.0f);
        out[3] = Pack(w->comp, 0.0f, 10.0f, 255.0f);
        out[4] = flags;
        w++;
        out += 5;
    }
    return 0x44;
}


void CarBody::Notify(const RVec3* v, const RVec3* at, int kind, void* c, void* by) {
    f32 m[12];
    f32* mtx = m;
    f32 z = 0.0f;
    f32 one = 1.0f;
    m[1] = z;
    m[0] = one;
    m[2] = z;
    m[3] = z;
    m[4] = one;
    m[5] = z;
    m[6] = z;
    m[7] = z;
    m[8] = one;
    m[9] = z;
    m[10] = z;
    m[11] = z;
    if (body_particle_system) {
        DrawPSysSticks(body_particle_system, mtx);
    }
}

extern "C" {

void SetCarBodyScale(CarBody* car, f32 scale) {
    if ((f32)__fabs(car->scale - scale) <= __float_epsilon[0]) {
        return;
    }
    car->scale = scale;
    ScaleSphereGroup(car->body_shape, car->scale);
    f32 k = car->scale;
    f32 k2 = k * k;
    car->setupA.mx = car->setupB.mx * k2;
    car->setupA.my = car->setupB.my * k2;
    car->setupA.mz = car->setupB.mz * k2;
    car->setupA.wheelbase = car->setupB.wheelbase * k;
    car->setupA.ftrack = car->setupB.ftrack * k;
    car->setupA.rtrack = car->setupB.rtrack * k;
    car->setupA.collideCmHeight = car->setupB.collideCmHeight * k;
    for (int i = 0; i < 4; ++i) {
        car->setupA.wheels[i].rideHeight = k * car->setupB.wheels[i].rideHeight;
    }
    ApplyCarSetup(car);
}

void SetDefaultCarModelMask(u32* flags) { *flags = 0x0FF807FF; }

int fn_8018BF54(int key) { return 0; }

void fn_8018BF5C(void) {}

}  // extern "C"

void CarBody::Update(void) {
    }


s32 CarBody::GetPacketSize(RPacket* pk) { return 0x44; }
