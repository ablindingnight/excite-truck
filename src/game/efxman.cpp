// The world sets up the race effects here, from skid marks and exhaust to birds and weather.
// Loading makes a record for each slot through the last real truck. It looks for the truck's efx.val
// and up to eight exhaust joints on its second detail model. World cleanup releases the records and tables.
// Restarting or entering post-race changes the serial number sent by physics. The next world update detects
// the change and resets effects without reloading files. Leaving the race can skip that update. Loading and
// resetting both end by setting the effects random seed to zero. A reset places any bird flocks first.
// Each world update copies pose, color and tire sizes from the truck's model, and motion, damage and wheel
// contacts from its draw state. It steps the effects, then hands callbacks the trucks sorted nearest first.
// A truck's distance is the smallest one to any camera checked, scaled for that view. A view that hides its
// own truck's body marks that truck inactive and stops checking it. Callbacks still get the whole list.
// Skid marks ask for the list only on a course with skid data. Truck splashes always ask for it, because
// the water test meant to gate them is always true.
// The ground renderer draws markings and track effects. Each view then gets a pass for lights, sparks, smoke
// and other effects. Once the event has been over for more than four seconds, only the first view draws.
// The optional second effects pass is unused. Both Versus views use the normal pass.
// Talks to: world, groundvis, carinfo, smoke, trail, sparks, skid, fire, waterpool, precip, birds, partemit.
#include "game/chunks.h"
#include "game/shadowvol.h"
#include "game/raceopts.h"
#include "game/partman.h"
#include "game/tutorial.h"
#include "game/partemit.h"
#include "game/sfline.h"
#include "game/trkefx.h"
#include "game/fire.h"
#include "game/birds.h"
#include "game/cartags.h"
#include "game/boostman.h"
#include "game/artanim.h"
#include "game/drawline.h"

struct RaceSetup;
#include "game/amaster.h"
#include "game/stuntpart.h"

// Address-only name kept private until the function has a proven role.
void OnStuntPartTrackDraw(void);
#include "game/strfunc.h"
#include "game/fence.h"
#include "game/carlights.h"
#include "game/mem.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/precip.h"
#include "game/gamemode.h"
#include "game/joint.h"
#include "game/valtable.h"
#include "game/efxman.h"
#include "game/efxcar.h"
#include "game/res.h"
#include "game/world.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/sunelev.h"
#include "game/carinfo.h"
#include "game/carbody.h"
#include "game/carmodel.h"
#include "macros.h"
#include <revolution/MTX.h>
#include "game/mathutil.h"
#include <math.h>
#include <stdlib.h>
#include "game/vec3_inl.h"
#include "game/skid.h"
#include "game/smoke.h"
#include "game/sparks.h"
#include "game/stub12.h"
#include "game/sunflare.h"
#include "game/trail.h"
#include "game/waterpool.h"
#include "game/zonelite.h"


struct EfxGlobals {
    EfxCar* cars;  // offset 0x0
    s32 count;     // offset 0x4
    // Set to 0 by init, free and each update; never read.
    u8 flag;       // offset 0x8
};

// CarInfo: game/carinfo.h (GetCarInfo; was a local CarDef view).




// Always 0: LoadAllEffects sets it from view 0's mode, which stays 0 (world.cpp GetWorldViewMode).
u8 gEfxSecondaryPassEnabled;
s32 gEfxCallbackCount;      // callback count
EfxInfo* gEfxCarTable;
u32 gEfxRandomSeed;      // random seed
EfxGlobals gEfxCars;
EfxEntry gEfxEntries[kRaceCarSlots];
EfxCallback gEfxCallbacks[16];

// Empty race effects hook. The caller starts loading car effects after it returns.
void OnLoadAllEffects(RaceSetup* a) {}

// Race start: clears the callback list and prepares the track tables, particles, chunk systems and shadow volumes.
void InitEfxSystems(RaceSetup* a) {
    gEfxCallbackCount = 0;
    InitTrackEffectTables();
    ResetParticleGlobals();
    ClearChunkSystems();
    InitShadowVolumes(a);
    InitFireModule();
    OnEfxInit();
    ResetArtTiming();
}

// Race end counterpart of InitEfxSystems.
void ShutdownEfxSystems(void) {
    ClearArtAnims();
    FreeShadowVolumes();
    ResetChunkSystemList();
    ShutdownParticleManager();
    FreeTrackEffectTables();
}

void InitializeEfxCars(RaceSetup* a);
void LoadPlayerCarEffects(void);
void SetRandomSeed(u32 seed);

// Load race effects and set the random seed last. The first view starts in the normal mode,
// so the optional second effects pass stays off.
void LoadAllEffects(RaceSetup* a) {
    OnLoadAllEffects(a);
    InitializeEfxCars(a);
    LoadPlayerCarEffects();
    LoadBirdFlocks();
    InitializeSmokeSystems();
    InitializeTerrainTrails();
    InitializeSparkEffects();
    InitSkidMarks();
    InitializeCarLights();
    InitializeFireSystems();
    InitWaterPools();
    LoadLineTexture();
    InitChunkSpins();
    InitializeFenceArray();
    InitSFLine();
    InitializeWeatherEffects();
    InitializeSunFlare();
    LoadUiFontAndMapGems();
    InitializeParticleEffects();
    InitializeStuntEffects();
    SortParticleSystems();
    gEfxSecondaryPassEnabled = GetWorldViewMode(0) > 1;
    SetRandomSeed(0);
}

void FreeEfxCarTable(void);
void FreeEfxCars(void);

// Frees every effect subsystem loaded by LoadAllEffects.
void FreeAllEfx(void) {
    FreeStuntParts();
    CleanupParticleEffects();
    FreeCarTags();
    FreeSunFlare();
    ShutdownPrecip();
    FreeSFLine();
    CleanupFenceResources();
    EndChunkSpins();
    ForgetLineTexture();
    FreeWaterPools();
    OnEfxFree();
    ReleaseFireResources();
    FreeCarLights();
    ShutdownSkidMarks();
    FreeSparkEffects();
    FreeTerrainTrails();
    CleanUpSmokeEffects();
    FreeFlocks();
    FreeEfxCarTable();
    FreeEfxCars();
}

// Puts every effect back to its starting state (for a restart) and reseeds the effects random generator with 0.
void ResetAllEfx(void) {
    InitBirdFlocks();
    ResetParticleSystems();
    ResetFireEffects();
    ResetSparkSystems();
    ResetSkidMarks();
    HideSunFlares();
    ResetCarLights();
    OnEfxReset();
    ResetEmittersAndTints();
    ResetChunkSystems();
    ResetTerrainTrails();
    ResetPrecip();
    ResetCarTags();
    ResetStuntParts();
    ResetLapStates();
    SetRandomSeed(0);
}

// Samples world time for particle births before effects run. PartSys can still add particles outside this window.
void EfxResetParticleTime(void) { ParticlePreUpdate(); }

// After drawing all world views, closes the particle addition period and updates each system with the saved time.
void EfxUpdateParticles(void) { ParticlePostUpdate(); }

void UpdateEfxCarData(void);
void SortEfxCars(void);
void RunEfxCallbacks(void);
void OnEfxSystemsUpdated(void);

// Per-frame update: copy the car data, update each subsystem, then sort the cars by distance and run the callbacks.
void UpdateAllEfx(void) {
    UpdateEfxCarData();
    UpdateFlocks();
    UpdateFireEffects();
    UpdateSmoke();
    UpdateTerrainTrails();
    UpdateSparkSystems();
    CompactActiveSkidStrips();
    UpdateShadowVolumes();
    UpdateCarLights();
    UpdateWaterPools();
    UpdateParticleEmitters();
    UpdateChunkSystems();
    UpdateFences();
    UpdatePrecip();
    UpdateStuntParts(GetWorldFrameTime());
    SortEfxCars();
    RunEfxCallbacks();
    OnEfxSystemsUpdated();
}

// The ground renderer requests skid marks, fences, arena models, Tutorial objects and birds.
// The unused second pass would draw at most the skid marks.
void DrawTrackObjectEffects(int mode) {
    if (mode == 1) {
        if (gEfxSecondaryPassEnabled) {
            DrawSkidMarks();
        }
    } else {
        DrawSkidMarks();
        DrawFences();
        DrawArenaModels();
        DrawTutorial3D();
        DrawBirds();
        OnStuntPartTrackDraw();
    }
}

// DrawBoostAreas has no manager here. Then calls DrawSFLine and the current mode's DrawGround.
void DrawRaceGroundMarkings(int) {
    DrawBoostAreas();
    DrawSFLine();
    GetGameMode()->DrawGround();
}

// Draw the later effects for the current view. The second pass is unused.
void DrawAllEfx(int mode) {
    if (mode != 1 || gEfxSecondaryPassEnabled) {
        DrawCarLightEffects(mode);
        DrawArenaEffects();
        DrawLapBanner();
        DrawWaterPools();
        DrawSparkEffects(mode);
        DrawParticleSystems(mode);
        DrawSmoke(mode);
        DrawTerrainTrails(mode);
        DrawFireEffects(mode);
        DrawScreenTints();
        DrawCarTags();
        DrawAllStuntParts();
    }
}

// Draws registered chunk systems first, then debris and terrain systems. Ignores the integer argument.
void DrawEfxSystems(int) {
    DrawAllChunkSystems();
    DrawAllSystems();
}

// Reports the number of real car slots in the effects array, zero after the array is freed.
s32 GetEfxCarCount(void) { return gEfxCars.count; }

// Returns a car's effects record by slot, independent of the distance order used for callbacks.
EfxCar* GetEfxCar(s32 i) { return &gEfxCars.cars[i]; }

// Adds a function that runs each frame with the sorted car list (room for 16; not checked).
void RegisterEfxCallback(EfxCallback cb) {
    int n = gEfxCallbackCount;
    gEfxCallbacks[n] = cb;
    gEfxCallbackCount = n + 1;
}

u32 NextEfxRandom(void);

// Advances the effects seed once and gives the modulus helper the full 31-bit result.
u32 EfxRandom(void) { return NextEfxRandom(); }

// Takes one effects random value modulo n for a choice from zero through n minus one. Requires nonzero n.
u32 EfxRandomMod(u32 n) { return EfxRandom() % n; }

// Chooses 24 through 47 glass shards. The water grid calls never run because no water3d.val ships.
int EfxRandomInt(int lo, int hi) { return lo + EfxRandomMod(hi - lo); }

// A float in lo..hi from the effects generator, using 17 random bits.
f32 EfxRandomFloat(f32 lo, f32 hi) {
    u32 r = NextEfxRandom() & 0x1FFFF;
    f32 d = hi - lo;
    return lo + d * (r / 131071.0f);
}

// Clears the effects node, the exhaust joint array and the joint count.
EfxInfo::EfxInfo(void) {
    node = 0;
    memset(ex, 0, sizeof(ex));
    n = 0;
}

// Frees the value table if node is set and clears the pointer.
EfxInfo::~EfxInfo(void) {
    if (node) {
        FreeValueTable(node);
        node = 0;
    }
}

// Loads the car's efx.val (if present) and finds its exhaust joints.
void EfxInfo::LoadEffectFile(const char* car, s32 model, u32 flags) {
    char buf[64];
    sprintf(buf, "%s.car/efx.val", car);
    if (ResourceExists(buf)) {
        node = LoadValueTable(buf);
    }
    SetupExhaustEffects(model, flags);
}

// Finds the model's exhaust joints in order (exhaust1, exhaust2 and so on, up to 8), stopping at the first missing one.
// With flag 0x100000 the names end in _20.
void EfxInfo::SetupExhaustEffects(s32 model, u32 flags) {
    const char* fmt = (flags & 0x100000) ? "exhaust%d_20" : "exhaust%d";
    char buf[32];
    for (n = 0; n < 8; n++) {
        sprintf(buf, fmt, n + 1);
        if (!FindJointMatrixByName(model, buf, &ex[n])) {
            break;
        }
    }
}

// Six callers, all in carlights.cpp, fire.cpp, precip.cpp and smoke.cpp.
// Checks the child key with spaces replaced by underscores. Returns zero without a node.
int CheckEffectKeyExists(EfxInfo* model, const char* key) {
    char buf[64];
    CopyWithUnderscores(buf, 64, key);
    if (model->node) {
        return model->node->HasChild(buf);
    }
    return 0;
}

// Looks up a child of the effects node using at most 63 bytes of the key, with spaces changed to underscores.
ValueNode* FindEffectNode(EfxInfo* model, const char* key) {
    char buf[64];
    CopyWithUnderscores(buf, 64, key);
    return model->node->FindChild(buf);
}

// A vector value from the named efx.val node; it is an error if the car's file has no such node.
ValVec3 GetEffectNodeVector(const EfxInfo* model, const char* node, const char* key) {
    if (!model->node || !model->node->FindChild(node)) {
        GamePanic("efx: this model doesn't support '%s'", node);
    }
    return model->node->FindChild(node)->GetVec3(key);
}

// Calls GamePanic for a missing table or child. Otherwise reads the child's vector or returns def for a missing key.
ValVec3 GetNodeVector3(const EfxInfo* model, const char* node, const char* key, ValVec3 def) {
    if (!model->node || !model->node->FindChild(node)) {
        GamePanic("efx: this model doesn't support '%s'", node);
    }
    return model->node->FindChild(node)->GetVec3Or(key, def);
}

// Looks up the model's exhaust joint matrix for torch, backfire and exhaust smoke effects.
ValMatrix* GetCarExhaustFrame(EfxInfo* model, int exhaust_index) { return model->ex[exhaust_index]; }

// Uses the effects table index to look up a named joint matrix on the car's second LOD model. Returns 1 on success.
int FindEfxCarJoint(EfxInfo* model, const char* name, ValMatrix** out) {
    u32 idx = model - gEfxCarTable;
    return FindJointMatrixByName(CarAt(idx)->GetSecondLodModel(), name, out);
}

// Loads the efx data of each car slot's car.
void LoadPlayerCarEffects(void) {
    int n = GetRealCarSlotCount();
    gEfxCarTable = new ("efx car tab") EfxInfo[n];
    for (int i = 0; i < GetRealCarSlotCount(); i++) {
        CarInfo* car_info = GetCarInfo(i);
        s32 model = CarAt(i)->GetSecondLodModel();
        gEfxCarTable[i].LoadEffectFile(car_info->setup.vehicleName, model, car_info->setup.vehicle_groups);
    }
}

// Deletes the per-car effects info array and clears its global pointer.
void FreeEfxCarTable(void) {
    delete[] gEfxCarTable;
    gEfxCarTable = 0;
}

// Returns the real car slot's effects record. Exhaust joints are looked up even if the vehicle has no efx.val.
EfxInfo* GetEffectInfo(s32 i) { return &gEfxCarTable[i]; }

// Allocates one EfxCar per real car slot, records the count and clears the flag and all entries.
void InitializeEfxCars(RaceSetup* a) {
    gEfxCars.cars = new ("EfxCarInfo tab") EfxCar[GetRealCarSlotCount()];
    gEfxCars.count = GetRealCarSlotCount();
    gEfxCars.flag = 0;
    memset(gEfxCars.cars, 0, gEfxCars.count * sizeof(EfxCar));
}

// Does no explicit setup per car. InitializeEfxCars zeroes the whole array after construction.
EfxCar::EfxCar(void) {}

// Deletes the EfxCar array and clears its pointer, count and flag.
void FreeEfxCars(void) {
    delete[] gEfxCars.cars;
    gEfxCars.cars = 0;
    gEfxCars.count = 0;
    gEfxCars.flag = 0;
}

// Copy the pose, color and tire radii from the model, and the motion and wheel contacts from the draw state.
// Record whether the car is active and whether all four wheels are grounded. Copy two more draw flags.
void UpdateEfxCarData(void) {
    EfxCar* effect_car = gEfxCars.cars;
    gEfxCars.flag = 0;
    for (int i = 0; i < gEfxCars.count; effect_car++, i++) {
        CarInfo* info = GetCarInfoByIndex(i);
        CarDrawState* draw = info->draw;
        CarModel* model = CarAt(i);
        effect_car->m = model->frame;
        effect_car->hint = draw->hint;
        effect_car->vel.x = draw->vel.x;
        effect_car->vel.y = draw->vel.y;
        effect_car->vel.z = draw->vel.z;
        if (!(FAbs(PSVECDotProduct(&draw->vel, &draw->vel)) <= FLT_EPSILON)) {
            ScaleVector(&effect_car->dir, draw->vel, 1.0f / (f32)sqrt(PSVECDotProduct(&draw->vel, &draw->vel)));
        } else {
            effect_car->dir.x = 0.0f;
            effect_car->dir.y = 0.0f;
            effect_car->dir.z = 0.0f;
        }
        effect_car->turbo_time_left = draw->turbo_time_left;
        effect_car->speed = draw->speed;
        effect_car->drive_throttle = draw->drive_throttle;
        effect_car->damage = draw->damage[0];
        effect_car->damage_state = draw->damage_state;
        effect_car->model_flags = draw->model_flags;
        effect_car->placement_serial = draw->placement_serial;
        effect_car->i6C = model->color;
        // Take contacts from the draw state and tire radii from the model. Bit 1 requires four grounded wheels.
        u32 flags = info->active != 0;
        int all = 1;
        for (int j = 0; j < 4; j++) {
            effect_car->wheels[j].pos.x = draw->wheels[j].pos.x;
            effect_car->wheels[j].pos.y = draw->wheels[j].pos.y;
            effect_car->wheels[j].pos.z = draw->wheels[j].pos.z;
            effect_car->wheels[j].world.x = draw->wheels[j].ground.x;
            effect_car->wheels[j].world.y = draw->wheels[j].ground.y;
            effect_car->wheels[j].world.z = draw->wheels[j].ground.z;
            effect_car->wheels[j].normal.x = draw->wheels[j].normal.x;
            effect_car->wheels[j].normal.y = draw->wheels[j].normal.y;
            effect_car->wheels[j].normal.z = draw->wheels[j].normal.z;
            effect_car->wheels[j].angular_speed = draw->wheels[j].angular_speed;
            effect_car->wheels[j].compression = draw->wheels[j].comp;
            effect_car->wheels[j].flags = draw->wheels[j].flags;
            effect_car->wheels[j].contact = draw->wheels[j].grounded;
            effect_car->wheels[j].surface = draw->wheels[j].groundH;
            effect_car->wheels[j].tire_radius = model->GetWheelTireRadius(j);
            all = all && draw->wheels[j].grounded;
        }
        if (all) {
            flags |= 2;
        }
        u16 bits = draw->flags;
        if (bits & 0x40) {
            flags |= 4;
        }
        if (bits & 0x20) {
            flags |= 8;
        }
        effect_car->flags = flags;
    }
}

// Empty hook after all registered callbacks receive the car entries sorted by distance.
void OnEfxSystemsUpdated(void) {}

// qsort order: nearest car first.
int CompareEfxEntries(const void* a, const void* b) {
    return 128.0f * (((const EfxEntry*)a)->dist - ((const EfxEntry*)b)->dist);
}

// Keep the smallest aspect-scaled squared distance among views checked. Stop at a view hiding this
// truck's body and mark the entry inactive. Sort near to far, treating differences under 1/128 as ties.
void SortEfxCars(void) {
    int carOf[4];
    ValMatrix cams[4];
    int i;
    int n = GetViewCount();
    for (i = 0; i < n; i++) {
        cams[i] = *GetViewCamera(i);
        carOf[i] = GetViewCar(i);
    }
    for (i = 0; i < gEfxCars.count; i++) {
        EfxCar* effect_car = GetEfxCar(i);
        const ValVec3* pos = &effect_car->m.pos;
        f32 s = GetViewAspectScale(0);
        s *= s;
        f32 best = PSVECSquareDistance(pos, &cams[0].pos);
        best *= s;
        int vis = i != carOf[0] || ViewShowsCarBody(0);
        for (int v = 1; vis && v < n; v++) {
            s = GetViewAspectScale(v);
            s *= s;
            f32 d = PSVECSquareDistance(pos, &cams[v].pos);
            d *= s;
            best = MinF(best, d);
            vis = i != carOf[v] || ViewShowsCarBody(v);
        }
        EfxEntry* entry = &gEfxEntries[i];
        entry->car = effect_car;
        entry->index = i;
        entry->dist = best;
        entry->active = vis;
    }
    qsort(gEfxEntries, gEfxCars.count, sizeof(EfxEntry), CompareEfxEntries);
}

// Calls every registered callback with the sorted car table and its size.
void RunEfxCallbacks(void) {
    for (int i = 0; i < gEfxCallbackCount; i++) {
        gEfxCallbacks[i](gEfxEntries, gEfxCars.count);
    }
}

// Restarts the effects random sequence at zero on both load and reset.
void SetRandomSeed(u32 seed) { gEfxRandomSeed = seed; }

// Linear congruential generator, kept to 31 bits.
u32 NextEfxRandom(void) {
    gEfxRandomSeed = (gEfxRandomSeed * 0x12B9B0A1 + 0x1CCE8AC1) & 0x7FFFFFFF;
    return gEfxRandomSeed;
}
