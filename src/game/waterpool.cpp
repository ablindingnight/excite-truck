// Make spray at truck wheels that reach or dip below the track's water level.
// 1. At race setup, make room for 512 drops and arrange to check for splashes as the
//    race runs. Even where no pool is visible, wheel height alone decides immersion.
// 2. While race time advances, check trucks moving faster than 2.5 units per second
//    and less than 50 units from the camera after scaling distance for the view.
//    In split screen use the smaller scaled distance. If either camera follows a
//    truck and hides its body, skip that truck in both views.
// 3. For each attached wheel low enough, request one drop for every four whole units
//    per second of horizontal truck speed, up to six drops per wheel per update.
//    Wheels need not touch the ground. Scatter drops at water level with a random
//    upward speed. Wheels on opposite sides give the drops opposite spins.
// 4. The particle system limits and draws the spray. Resetting the race clears the
//    drops. Unloading the effects frees the spray system. The main water draws separately.
// Unused: no US course supplies the flat water model, rippling pools or shallow pools.
// A rippling pool would also mark a puddle for Excite Race.
// Talks to: efxman, water, partman, trkefx, world, model and betarace.
#include "game/mem.h"
#include "game/partsys.h"
#include <string.h>
#include "game/common.h"
#include "game/floatops.h"
#include "game/efxcar.h"
#include "game/carmodel.h"
#include "game/mrender.h"
#include "game/efxman.h"
#include "game/res.h"
#include "game/trkefx.h"
#include "game/world.h"
#include "game/water.h"
#include "game/model.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/modelinfo.h"
#include "game/partparams.h"
#include "game/plainvec.h"
#include <revolution/MTX/vec.h>
#include "macros.h"
#include <revolution/MTX.h>
#include <math.h>
#include "game/mathutil.h"
#include "game/sqrtf.h"
#include "game/vecmul.h"
#include "game/round.h"
#include "game/vec3_inl.h"
#include "game/v2.h"
#include "game/v2ops.h"
#include "game/betarace.h"
#include "game/waterpool.h"

struct PoolDesc {
    // Unused: no pool is made (no water3d.val). Wave height scale, 0.25: y = origin.y + scale * height / 65535.
    f32 scale;      // offset 0x0
    f32 unk4;       // offset 0x4: never read
    f32 wave_slow;  // offset 0x8: slows the waves; at 1 they stop spreading
    // Unused: no pool is made (no water3d.val). 0.9875; each step multiplies by 0.9 + 0.1 * damping.
    f32 damping;    // offset 0xC
    f32 ripple_rate;  // offset 0x10: added to the ripple timer each update
    // Unused: no pool is made (no water3d.val). 0.05: each random ripple adds up to +/- this times 32767.
    f32 ripple_amplitude;      // offset 0x14
    // Unused: no pool is made (no water3d.val). Vertex RGB, -1 (white); the pool keeps the low 24 bits.
    u32 color;      // offset 0x18
    // Unused: no pool is made (no water3d.val). Alpha 0x20 where the reflected view ray is vertical.
    u8 minAlpha;    // offset 0x1C
    // Unused: no pool is made (no water3d.val). Alpha 0xE4 where the reflected view ray is level.
    u8 maxAlpha;    // offset 0x1D
};

// Origin plus the in-plane right and up extents (x, z).
struct PoolGeom {
    // Unused: no water3d.val or water2d.val ships. The "origin" key: the corner of a pool or shallow.
    ValVec3 origin;  // offset 0x0
    // Unused: no water3d.val or water2d.val ships. The "right" key: one side, as x and z.
    ValPoint right;  // offset 0xC
    // Unused: no water3d.val or water2d.val ships. The "up" key: the other side, as x and z.
    ValPoint up;     // offset 0x14
};

// One vertex of the pool's grid. Not a TVtx: its position is plain, so a new array of them needs no setup.
struct PoolVtx {
    // Unused: no pool is made (no water3d.val). Grid point on the plane, lifted by its wave height.
    Vec pos;    // offset 0x0
    // Unused: no pool is made (no water3d.val). desc.color with the view-dependent alpha in the top byte.
    u32 color;  // offset 0xC
    // Unused: no pool is made (no water3d.val). Texture s from the reflected view ray (0.5 + r.x * m).
    f32 s;      // offset 0x10
    // Unused: no pool is made (no water3d.val). Texture t from the reflected view ray (0.5 + r.z * m).
    f32 t;      // offset 0x14
};

class WaterPool {
public:
    WaterPool(const PoolDesc* pool_desc, const PoolGeom* geometry, const char* texName);
    ~WaterPool(void);
    int IsVisible(void);
    void GetSphere(ValVec3* out_center, f32* out_radius);
    void Update(void);
    void Draw(void);
    void AddHeight(int x, int y, f32 amount);
    int ContainsPoint(const ValVec3* position);
    void CalculateNormal(ValVec3* normal, int x, int y);
    void SetVertex(PoolVtx* vertex, int x, int y);
    void UpdateSimulation(void);
    void SplashCar(const EfxEntry* car_entry);
    void SplashBody(const ValVec3* position, const ValVec3* vel, f32 body_radius);
    void SplashWheel(EfxCar* car, int wheel);

    // Unused: no pool is made (no water3d.val). One allocation holding both height grids (nx * ny s16 each).
    s16* buf;          // offset 0x0
    // Unused: no pool is made (no water3d.val). The current heights: drawn and splashed; swapped with prev each step.
    s16* cur;          // offset 0x4
    // Unused: no pool is made (no water3d.val). The previous heights; each step writes the new ones here and swaps.
    s16* prev;         // offset 0x8
    // Unused: no pool is made (no water3d.val). Points across, 1.333 per unit of right; 3 or more, nx * ny <= 0x200.
    s32 nx;            // offset 0xC
    // Unused: no pool is made (no water3d.val). Grid points along up, 1.333 per unit; at least 3.
    s32 ny;            // offset 0x10
    // Unused: no pool is made (no water3d.val). Copy of the loader's PoolDesc (same for every pool), colour RGB only.
    PoolDesc desc;     // offset 0x14
    // Unused: no pool is made (no water3d.val). Adds ripple_rate per Update; at 1 it adds a random ripple and drops 1.
    f32 timer;         // offset 0x34
    // Unused: no pool is made (no water3d.val). Grid point (0, 0); its y is the water surface height.
    ValVec3 origin;        // offset 0x38
    // Unused: no pool is made (no water3d.val). x step per grid column: right.x / (nx - 1).
    f32 dxx;           // offset 0x44
    // Unused: no pool is made (no water3d.val). z step per grid column: right's z / (nx - 1).
    f32 dxz;           // offset 0x48
    // Unused: no pool is made (no water3d.val). x step per grid row: up.x / (ny - 1).
    f32 dyx;           // offset 0x4C
    // Unused: no pool is made (no water3d.val). z step per grid row: up's z / (ny - 1).
    f32 dyz;           // offset 0x50
    // Unused: no pool is made (no water3d.val). Grid middle at origin y; read by IsVisible, GetSphere and SplashCar.
    ValVec3 center;        // offset 0x54
    // Unused: no pool is made (no water3d.val). Centre to origin; IsVisible, GetSphere, SplashCar, AddBetaRacePuddle.
    f32 radius;        // offset 0x60
    // Unused: no pool is made (no water3d.val). Camera position saved by Draw; SetVertex reflects eye-to-vertex.
    ValVec3 eye;           // offset 0x64
    // Unused: no pool is made (no water3d.val). Two-row vertex cache (2 * nx) that Draw refills row by row.
    PoolVtx* verts;    // offset 0x70
    // Unused: no pool is made (no water3d.val). The node's texture_name, loaded; Draw draws with it.
    s32 tex;           // offset 0x74
};

class WaterShallow {
public:
    WaterShallow(const PoolGeom* geometry, const char* texName);
    ~WaterShallow(void);
    void Draw(void);
    int IsVisible(void);
    void SplashCar(const EfxEntry* car_entry);
    int ContainsPoint(const ValVec3* position);
    void SplashWheel(EfxCar* car, int wheel);

    // Unused: no shallow is made (no water2d.val). origin, +right, +up and +right+up, at y of origin.
    ValVec3 corners[4];  // offset 0x0
    // Unused: no shallow is made (no water2d.val). Midpoint of corners 0 and 3; for culling and the car distance test.
    ValVec3 center;      // offset 0x30
    // Unused: no shallow is made (no water2d.val). center to corner 0; culls the draw and gates SplashCar.
    f32 radius;      // offset 0x3C
    // Unused: no shallow is made (no water2d.val). The node's texture_name, loaded; Draw draws with it.
    s32 tex;         // offset 0x40
};

// The abstract editing interface. The game has its vtable (nine empty slots: every member is pure) although nothing
// refers to it: this file once constructed a WaterIface (see WaterCreateEditIface below).
class IWaterIface {
public:
    virtual ~IWaterIface(void) = 0;
    virtual s32 Name(void) = 0;
    virtual s32 Data(void) = 0;
    virtual int Unk14(void) = 0;
    virtual void OnBegin(void) = 0;
    virtual void OnEnd(void) = 0;
    virtual void Show(void) = 0;
    virtual void Hide(void) = 0;
    virtual u8 Shown(void) = 0;
};
// Unused: only WaterIface derives from it, and nothing makes one. Does nothing.
inline IWaterIface::~IWaterIface(void) {}

// The water editing interface (only its destructor and accessors survive).
class WaterIface : public IWaterIface {
public:
    virtual ~WaterIface(void);
    // Unused: nothing makes a WaterIface (WaterCreateEditIface has no caller). Returns name.
    virtual s32 Name(void) { return name; }
    // Unused: nothing makes a WaterIface. Returns data.
    virtual s32 Data(void) { return data; }
    // Unused: nothing makes a WaterIface. Returns 0.
    virtual int Unk14(void) { return 0; }
    // Unused: nothing makes a WaterIface. Calls the empty Begin.
    virtual void OnBegin(void) { Begin(); }
    // Unused: nothing makes a WaterIface. Calls the empty End.
    virtual void OnEnd(void) { End(); }
    // Unused: nothing makes a WaterIface. Sets shown to 1.
    virtual void Show(void) { shown = 1; }
    // Unused: nothing makes a WaterIface. Sets shown to 0.
    virtual void Hide(void) { shown = 0; }
    // Unused: nothing makes a WaterIface. Returns shown.
    virtual u8 Shown(void) { return shown; }
    void Close(void);
    void Begin(void);
    void End(void);

    u8 pad4[0x10 - 0x4];
    // Unused: never set; the only maker of a WaterIface has no caller. Name returns it.
    s32 name;  // offset 0x10
    u8 pad14[0x64 - 0x14];
    // Unused: never set; the only maker of a WaterIface has no caller. Data returns it.
    s32 data;  // offset 0x64
    // Unused: never made in the game; Show sets it to 1, Hide to 0, Shown returns it.
    u8 shown;  // offset 0x68
};




// Includes both endpoints with a float epsilon allowance for water grid coordinates and world X and Z.
static inline int InRange(f32 v, f32 lo, f32 hi) {
    return v >= lo - FLT_EPSILON && v <= hi + FLT_EPSILON;
}

s32 gFlatWaterModel = -1;      // flat water model
WaterPool* gWaterPools[8];
WaterShallow* gWaterShallows[16];
s32 gWaterPoolCount;           // pool count
s32 gShallowWaterCount;           // shallow count
PartSys* gSplashParticles;         // splash emitter
s32 lbl_8055F7FC;  // written, never read

// Not a game function: it holds the strings of stripped editing code.
void LoadFlatWaterSettings(ValueNode* node, WaterIface* w) {
    GamePanic("water iface");
    GamePanic("Flat Water");
    node->GetReal("amplitude");
    node->GetReal("viscosity");
    node->GetReal("disturbance_rate");
    node->GetReal("disturbance_amount");
    node->GetReal("min_alpha");
    node->GetReal("max_alpha");
    FindTrackEffectNode("flat_water");
}

void LoadFlatWaterModel(void);
void UnloadFlatWaterModel(void);
void CheckWaterPoolSpacing(void);
void Load3DWaterPools(void);
void Free3DWaterPools(void);
void LoadShallowWater(void);
void FreeShallowWater(void);
void CreateWaterSplashParticles(void);
void FreeWaterSplashParticles(void);
void SplashCarInWater(EfxCar* car);
void SplashCars(const EfxEntry* car_entry, int n);
void OnWaterPoolsFreed(void);

// Loads the flat water model, the 3D pools and the shallows, creates the splash particles and checks the pool spacing.
// Registers SplashCars as an efx callback when HasWater() or there is any pool or shallow. HasWater() is always 1
// (it tests the array gWaterSystems against 0), so this always registers.
void InitWaterPools(void) {
    lbl_8055F7FC = 0;
    LoadFlatWaterModel();
    Load3DWaterPools();
    LoadShallowWater();
    CreateWaterSplashParticles();
    CheckWaterPoolSpacing();
    if (HasWater() || gWaterPoolCount > 0 || gShallowWaterCount > 0) {
        RegisterEfxCallback(SplashCars);
    }
}

// Frees splash particles, shallow water and 3D pools, then unloads the flat water model.
void FreeWaterPools(void) {
    FreeWaterSplashParticles();
    FreeShallowWater();
    Free3DWaterPools();
    UnloadFlatWaterModel();
    OnWaterPoolsFreed();
}

// Runs but does nothing: no US course supplies rippling pools.
// With pools loaded, the game would advance every pool's waves only if the game clock advanced
// by more than about 0.119 microseconds since the last world update.
void UpdateWaterPools(void) {
    if (FAbs(GetWorldFrameTime()) <= FLT_EPSILON) {
        return;
    }
    for (int i = 0; i < gWaterPoolCount; i++) {
        gWaterPools[i]->Update();
    }
}

// Draws the flat water model when loaded, then, of the visible 3D pools, only the one nearest the camera (distance to
// its centre less its radius), then every visible shallow.
void DrawWaterPools(void) {
    if (gFlatWaterModel != -1) {
        mrModelDraw(gFlatWaterModel);
    }
    WaterPool* best = 0;
    f32 bestDist = 0.0f;
    int i;
    for (i = 0; i < gWaterPoolCount; i++) {
        WaterPool* pool = gWaterPools[i];
        if (pool->IsVisible()) {
            ValVec3 c ;
            f32 r;
            pool->GetSphere(&c, &r);
            f32 d = GetDistanceToCamera(&c) - r;
            if (!best || d < bestDist) {
                best = pool;
                bestDist = d;
            }
        }
    }
    if (best) {
        best->Draw();
    }
    for (int k = 0; k < gShallowWaterCount; k++) {
        if (gWaterShallows[k]->IsVisible()) {
            gWaterShallows[k]->Draw();
        }
    }
}

// Does nothing; FreeWaterPools calls it last.
void OnWaterPoolsFreed(void) {}

// Unused: nothing makes a WaterIface. Calls the empty Close.
WaterIface::~WaterIface(void) { Close(); }

// Not a game function: it holds constants of stripped editing code.
static f32 RippleDamp(f32 a, f32 b) {
    f32 d = 0.9f * a;
    d += 0.05f * b;
    return d + 0.1f;
}

// Skip splash checks if game time has advanced by zero or nearly zero since the last update.
// Check trucks moving faster than 2.5 metres per second and less than 50 metres from the camera
// after scaling distance for the view. In split screen use the smaller scaled distance.
// Skip the truck in both views if either camera follows it and hides its body.
// For each qualifying truck, check attached wheels against the water level even on courses without pools.
// The game always treats the course as having water.
// Unused: rippling and shallow pools would be checked first. No course supplies either kind.
void SplashCars(const EfxEntry* car_entry, int n) {
    f32 far = 2500.0f;
    if (FAbs(GetWorldFrameTime()) <= FLT_EPSILON) {
        return;
    }
    for (int i = 0; i < n; car_entry++, i++) {
        if (car_entry->dist < far && car_entry->car->speed > 2.5f && car_entry->active) {
            for (int j = 0; j < gWaterPoolCount; j++) {
                gWaterPools[j]->SplashCar(car_entry);
            }
            for (int j = 0; j < gShallowWaterCount; j++) {
                gWaterShallows[j]->SplashCar(car_entry);
            }
            if (HasWater()) {
                SplashCarInWater(car_entry->car);
            }
        }
    }
}

// Loads "flatwtr.mod" into gFlatWaterModel (-1 when the resource is missing). Sets the water wave period and amplitude
// to 2.0f and 0.025f, or to the "flat_water" track effect node's "period" and "amplitude" when that node exists.
void LoadFlatWaterModel(void) {
    f32 period = 2.0f;
    f32 amplitude = 0.025f;
    const char* table = "flat_water";
    const char* model = "flatwtr.mod";
    if (ResourceExists(model)) {
        gFlatWaterModel = mrModelLoad(model, 0, 0);
    } else {
        gFlatWaterModel = -1;
    }
    ValueNode* node = FindTrackEffectNode(table);
    if (node) {
        period = node->GetReal("period");
        amplitude = node->GetReal("amplitude");
    }
    mrSetWaterWavePeriod(period);
    mrSetWaterWaveAmplitude(amplitude);
}

// Releases one flat water model reference when the handle differs from -1. Leaves the handle unchanged.
void UnloadFlatWaterModel(void) {
    if (gFlatWaterModel != -1) {
        mrModelUnload(gFlatWaterModel);
    }
}

// Panics "water: pools are too close" when two 3D pools' sphere centres are less than 250.0f plus both radii apart.
void CheckWaterPoolSpacing(void) {
    for (int i = 0; i < gWaterPoolCount; i++) {
        ValVec3 c ;
        f32 r;
        gWaterPools[i]->GetSphere(&c, &r);
        for (int j = i + 1; j < gWaterPoolCount; j++) {
            ValVec3 c2 ;
            f32 r2;
            gWaterPools[j]->GetSphere(&c2, &r2);
            if (PSVECDistance(&c, &c2) < r2 + (250.0f + r)) {
                GamePanic("water: pools are too close");
            }
        }
    }
}

// Makes a WaterPool from each child of "water3d.val" (when it loads) with its "origin", "right", "up" and
// "texture_name" and the same defaults for all (scale 0.25, damping 0.9875, ripple_rate and ripple_amplitude
// 0.05, white, alpha 0x20 to 0xE4). Panics on more than 8 pools.
void Load3DWaterPools(void) {
    gWaterPoolCount = 0;
    ValueTable* table = TryLoadValueTable("water3d.val");
    if (table) {
        PoolDesc pool_desc;
        memset(&pool_desc, 0, sizeof(pool_desc));
        pool_desc.scale = 0.25f;
        pool_desc.unk4 = 0.0f;
        pool_desc.wave_slow = 0.0f;
        pool_desc.damping = 0.9875f;
        pool_desc.ripple_rate = 0.05f;
        pool_desc.ripple_amplitude = 0.05f;
        pool_desc.color = -1;
        pool_desc.minAlpha = 0x20;
        pool_desc.maxAlpha = 0xE4;
        for (int i = 0; table->GetChild(i); i++) {
            if (gWaterPoolCount >= 8) {
                GamePanic("water: exceeded pool limit (%d)", 8);
            }
            ValueNode* node = table->GetChild(i);
            const char* tex = node->GetValue("texture_name");
            PoolGeom geometry;
            geometry.origin = node->GetVec3("origin");
            geometry.right = node->GetPoint("right");
            geometry.up = node->GetPoint("up");
            WaterPool* pool = new ("water pool") WaterPool(&pool_desc, &geometry, tex);
            gWaterPools[gWaterPoolCount] = pool;
            gWaterPoolCount++;
        }
        FreeValueTable(table);
    }
}

// Deletes the registered 3D water pools and resets their count to zero.
void Free3DWaterPools(void) {
    for (int i = 0; i < gWaterPoolCount; i++) {
        delete gWaterPools[i];
    }
    gWaterPoolCount = 0;
}

// Makes a WaterShallow from each child of "water2d.val" (when it loads) with its "origin", "right", "up" and
// "texture_name". Panics on more than 16 shallows.
void LoadShallowWater(void) {
    gShallowWaterCount = 0;
    ValueTable* table = TryLoadValueTable("water2d.val");
    if (table) {
        for (int i = 0; table->GetChild(i); i++) {
            if (gShallowWaterCount >= 16) {
                GamePanic("water: exceeded shallow limit (%d)", 16);
            }
            ValueNode* node = table->GetChild(i);
            const char* tex = node->GetValue("texture_name");
            PoolGeom geometry;
            geometry.origin = node->GetVec3("origin");
            geometry.right = node->GetPoint("right");
            geometry.up = node->GetPoint("up");
            WaterShallow* shallow = new ("water shallow") WaterShallow(&geometry, tex);
            gWaterShallows[gShallowWaterCount] = shallow;
            gShallowWaterCount++;
        }
        FreeValueTable(table);
    }
}

// Deletes the shallow water objects and resets the shallow water count to zero.
void FreeShallowWater(void) {
    for (int i = 0; i < gShallowWaterCount; i++) {
        delete gWaterShallows[i];
    }
    gShallowWaterCount = 0;
}

// Reads "splash_texture" (default "splash.tex") and "shading" (0.75) from the track effect node "water", then creates
// the "splash" particle system (type 2, up to 0x200 particles, life 0.75) with them as gSplashParticles.
void CreateWaterSplashParticles(void) {
    const char* tex = "splash.tex";
    f32 shading = 0.75f;
    ValueNode* node = FindTrackEffectNode("water");
    if (node) {
        tex = node->GetString("splash_texture", tex);
        shading = node->GetFloat("shading", shading);
    }
    // Always true: HasWater() is always 1.
    if (HasWater() || gWaterPoolCount > 0 || gShallowWaterCount > 0) {
        PartParams particle_params;
        particle_params.type = 2;
        particle_params.maxParticles = 0x200;
        particle_params.maxLife = 0.75f;
        particle_params.spewRate = 0.75f;
        particle_params.spread = ValV3(1.0f, 1.0f, 1.0f);
        particle_params.velScale = ValV3(1.0f, 1.0f, 1.0f);
        particle_params.upKick = 0.5f;
        particle_params.gravity = 0.75f;
        particle_params.drag = 0.5f;
        particle_params.priority = 5;
        particle_params.shading = shading;
        particle_params.sizeConst = 0.75f;
        particle_params.sizeRamp = 0.25f;
        particle_params.alphaConst = 1.0f;
        particle_params.alphaRamp = -1.0f;
        particle_params.blueConst = 1.0f;
        particle_params.greenConst = 1.0f;
        particle_params.redConst = 1.0f;
        particle_params.angConst = 1.0f;
        gSplashParticles = CreateParticleSystem(&particle_params, "splash", tex);
    } else {
        gSplashParticles = 0;
    }
}

// Destroys the splash particle system if present and clears its pointer.
void FreeWaterSplashParticles(void) {
    if (gSplashParticles) {
        DestroyParticleSystem(gSplashParticles);
        gSplashParticles = 0;
    }
}

// For each attached wheel at or below water level, request one drop per full four
// units per second of horizontal truck speed, up to six per update. Start each drop
// at water level within half a unit of the wheel along each horizontal axis.
// Add speed-dependent kicks along the truck's sideways and upward axes to the truck's
// velocity. Scatter both horizontal speeds and replace the vertical speed with a
// random upward speed. The particle system adds further scatter.
void SplashCarInWater(EfxCar* car) {
    for (int i = 0; i < 4; i++) {
        if (car->wheels[i].flags & 8) {
            continue;
        }
        const ValVec3* wheel_pos = &car->wheels[i].pos;
        ValVec3 p ;
        MulVecM(&p, wheel_pos, &car->m.rot);
        AddVec3(&p, p, car->m.pos);
        if (p.y > GetWaterHeight()) {
            continue;
        }
        p.y += 0.5f;
        f32 side = wheel_pos->x > 0.0f ? 1.0f : -1.0f;
        f32 kick = 0.2f + 0.1f * (car->speed * side);
        f32 up = 0.2f + 0.1f * car->speed;
        ValVec3 v ;
        AddScaledVec3(&v, car->vel, car->m.rot.x, kick);
        up = MinF(5.0f, up);
        V2C flat;
        AddScaledVec3(&v, v, car->m.rot.y, up);
        flat.Set(car->vel.x, car->vel.z);
        f32 s = SqrtF(Len2(flat.x, flat.y));
        int n = (int)(0.25f * s) < 6 ? (int)(0.25f * s) : 6;
        for (int k = 0; k < n; k++) {
            ValVec3 q = p;
            q.x = q.x + EfxRandomFloat(-0.5f, 0.5f);
            q.z = q.z + EfxRandomFloat(-0.5f, 0.5f);
            q.y = GetWaterHeight();
            f32 a = 2.0f < 0.125f * s ? 2.0f : 0.125f * s;
            ValVec3 w = v;
            w.x = w.x + EfxRandomFloat(-a, a);
            w.y = 2.0f * EfxRandomFloat(0.0f, a);
            w.z = w.z + EfxRandomFloat(-a, a);
            f32 dir = wheel_pos->x > 0.0f ? 1.0f : -1.0f;
            EmitParticleTrail(gSplashParticles, &q, &w, -dir * EfxRandomFloat(0.0f, M_PI));
        }
    }
}


// Sizes the height grid at 1.333 points per unit of the right and up extents (panics when a side is under 3 or the
// grid passes 0x200 points), allocates the zeroed cur and prev grids and a two-row vertex cache, copies pool_desc
// (colour RGB only), origin, cell steps, centre and radius, loads texName and adds a beta race puddle there.
WaterPool::WaterPool(const PoolDesc* pool_desc, const PoolGeom* geometry, const char* texName) {
    memset(&desc, 0, sizeof(desc));
    nx = 1.333f * sqrtf(Len2(geometry->right.x, geometry->right.y));
    ny = 1.333f * sqrtf(Len2(geometry->up.x, geometry->up.y));
    if (nx < 3 || ny < 3 || nx * ny > 0x200) {
        GamePanic("water: too small or too big (%dx%d)", nx, ny);
    }
    buf = new ("water mesh") s16[ny * (nx * 2)];
    memset(buf, 0, ny * (nx * 2 * sizeof(*buf)));
    cur = buf;
    prev = buf + nx * ny;
    desc = *pool_desc;
    desc.color &= 0xFFFFFF;
    timer = 0.0f;
    origin.x = geometry->origin.x;
    origin.y = geometry->origin.y;
    origin.z = geometry->origin.z;
    f32 ix = 1.0f / (nx - 1);
    dxx = geometry->right.x * ix;
    dxz = geometry->right.y * ix;
    f32 iy = 1.0f / (ny - 1);
    dyx = geometry->up.x * iy;
    dyz = geometry->up.y * iy;
    SetVec(&center, geometry->origin.x + 0.5f * (geometry->right.x + geometry->up.x), geometry->origin.y,
           geometry->origin.z + 0.5f * (geometry->right.y + geometry->up.y));
    radius = PSVECDistance(&center, &origin);
    verts = new ("water vcache") PoolVtx[nx * 2];
    tex = LoadTextureByName(texName, 0);
    ValVec3 c ;
    ValVec3 r ;
    ValVec3 u ;
    FromGround(&r, &geometry->right);
    FromGround(&u, &geometry->up);
    AddScaledVec3(&c, geometry->origin, r, 0.5f);
    AddScaledVec3(&c, c, u, 0.5f);
    AddBetaRacePuddle(&c, radius);
}

// Not a game function: it holds the strings of stripped editing code.
void HandleWaterEditCommand(ValueNode* n, f32 theta, f32 x, f32 y) {
    GamePanic("theta %f", theta);
    GamePanic("origin %f %f", x, y);
    GamePanic("origin = (%0.2f, %0.2f), theta = %0.2f", x, y, theta);
    GamePanic("Unknown water command");
    GamePanic("water: tried to create editing interface in non-edit mode");
}

// Forgets the pool texture, then deletes the vertex array and the separate buffer array.
WaterPool::~WaterPool(void) {
    gxForgetTexture(tex);
    delete[] verts;
    delete[] buf;
}

// Requires squared distance times squared aspect scale below (250 + radius) squared,
// then tests the pool sphere on screen.
int WaterPool::IsVisible(void) {
    f32 z = GetViewAspectScale(-1);
    z = Sq(z);
    f32 s = GetSquaredDistanceToCamera(&center);
    s *= z;
    f32 lim = (250.0f + radius) * (250.0f + radius);
    return s < lim && IsSphereOnScreen(&center, radius);
}

// Copies the pool's stored sphere center and radius to the two outputs.
void WaterPool::GetSphere(ValVec3* out_center, f32* out_radius) {
    out_center->x = center.x;
    out_center->y = center.y;
    out_center->z = center.z;
    *out_radius = radius;
}

// Each time the timer reaches 1, adds a random ripple (up to ripple_amplitude) at a random inner point and takes 1
// off the timer; the timer grows by the pool's ripple_rate each call. Then runs the water simulation.
void WaterPool::Update(void) {
    if (timer >= 1.0f - FLT_EPSILON) {
        f32 height = EfxRandomFloat(-desc.ripple_amplitude, desc.ripple_amplitude);
        int y = EfxRandomInt(1, ny - 2);
        int x = EfxRandomInt(1, nx - 2);
        AddHeight(x, y, height);
        timer = timer + (desc.ripple_rate - 1.0f);
    } else {
        timer = timer + desc.ripple_rate;
    }
    UpdateSimulation();
}

// Unused: no water3d.val ships, so no pool is drawn. Adds a pool vertex to the strip for WaterPool::Draw.
static inline void DrawVertex(const PoolVtx& v, int strip) { AddStripDrawVertex(v.pos, v.s, v.t, v.color, strip); }

// Saves the camera position in eye, then draws the height grid with the pool's texture as strips between each pair
// of rows, filling the two-row vertex cache row by row with SetVertex (position, reflection mapping and alpha).
void WaterPool::Draw(void) {
    int n = (ny - 1) * (nx * 2);
    int i;
    const ValMatrix* cam = GetCameraMatrix();
    eye.x = cam->pos.x;
    eye.y = cam->pos.y;
    eye.z = cam->pos.z;
    BeginTexturedDrawWorld(tex);
    if (BeginStripDraw(n)) {
        PoolVtx* rows[2];
        rows[0] = verts;
        rows[1] = verts + nx;
        for (i = 0; i < nx; i++) {
            SetVertex(&rows[0][i], i, 0);
        }
        for (int j = 1; j < ny; j++) {
            for (i = 0; i < nx; i++) {
                SetVertex(&rows[j & 1][i], i, j);
                DrawVertex(rows[1 - (j & 1)][i], i > 0);
                DrawVertex(rows[j & 1][i], i > 0);
            }
        }
        EndStripDraw();
    }
    EndTexturedDraw();
}

// Unless the car is farther from the pool centre (in x and z) than the radius, calls SplashWheel for each wheel
// still on the car, then SplashBody at the centre of the car's second LOD model with 0.8f * its radius.
void WaterPool::SplashCar(const EfxEntry* car_entry) {
    if (Sq(car_entry->car->m.pos.x - center.x) + Sq(car_entry->car->m.pos.z - center.z) > Sq(radius)) {
        return;
    }
    for (int w = 0; w < 4; w++) {
        if (!(car_entry->car->wheels[w].flags & 8)) {
            SplashWheel(car_entry->car, w);
        }
    }
    ModelInfo* info = GetModelInfo(CarAt(car_entry->index)->GetSecondLodModel());
    EfxCar* car = car_entry->car;
    ValVec3 c ;
    MulVecM(&c, &info->center, &car->m.rot);
    AddVec3(&c, c, car->m.pos);
    SplashBody(&c, &car_entry->car->vel, 0.8f * info->radius);
}

// Writes the surface normal of grid cell (x, y) into normal: (0, 1, 0) on the border cells, otherwise built from the
// height differences of the neighbouring cells in cur and the pool's dxx, dyx, dxz and dyz, then normalized.
void WaterPool::CalculateNormal(ValVec3* normal, int x, int y) {
    if (x == 0 || x == nx - 1 || y == 0 || y == ny - 1) {
        normal->x = 0.0f;
        normal->y = 1.0f;
        normal->z = 0.0f;
        return;
    }
    int i = x + y * nx;
    s16* h = cur;
    f32 gx = (1.0f / 65535.0f) * (0.5f * (h[i - 1] - h[i + 1]));
    f32 gy = (1.0f / 65535.0f) * (0.5f * (h[x + (y - 1) * nx] - h[x + (y + 1) * nx]));
    normal->x = gx * dxx + gy * dyx;
    normal->y = (1.0f - Sq(gx)) + (1.0f - Sq(gy));
    normal->z = gx * dxz + gy * dyz;
    PSVECNormalize(normal, normal);
}

// Fills grid cell (x, y)'s vertex: position from origin, the cell steps and the cur height times desc.scale; s and t
// from the eye-to-vertex vector reflected off the CalculateNormal normal; alpha from minAlpha to maxAlpha.
void WaterPool::SetVertex(PoolVtx* vertex, int x, int y) {
    s16 h = cur[x + y * nx];
    SetVec(&vertex->pos, origin.x + x * dxx + y * dyx,
           origin.y + (1.0f / 65535.0f) * (desc.scale * h), origin.z + x * dxz + y * dyz);
    ValVec3 n ;
    CalculateNormal(&n, x, y);
    ValVec3 d ;
    SubVec(&d, &vertex->pos, &eye);
    f32 k = -2.0f * PSVECDotProduct(&n, &d);
    ValVec3 r ;
    AddScaledVec3(&r, d, n, k);
    PSVECNormalize(&r, &r);
    f32 m = 0.5f / (f32)sqrt(Sq(1.0f + r.y) + (Sq(r.x) + Sq(r.z)));
    vertex->s = 0.5f + r.x * m;
    vertex->t = 0.5f + r.z * m;
    vertex->color = desc.color |
                    (desc.minAlpha + (int)((desc.maxAlpha - desc.minAlpha) * (1.0f - Sq(r.y)))) << 24;
}

// Steps the wave heights once: for each inner cell, writes damp * (a * h + c * (sum of its 4 neighbours) - prev) into
// prev, clamped to s16, with c = (4.5 * (1 - wave_slow) * GetWorldFrameTime())^2, a = 2 - 4c and damp = 0.9 + 0.1 *
// damping; then swaps cur and prev.
void WaterPool::UpdateSimulation(void) {
    f32 damp = 0.9f + 0.1f * desc.damping;
    f32 c = 4.5f * (1.0f - desc.wave_slow) * GetWorldFrameTime();
    c = Sq(c);
    f32 a = 2.0f - 4.0f * c;
    for (int y = 1; y < ny - 1; y++) {
        for (int x = 1; x < nx - 1; x++) {
            int i = x + y * nx;
            s16* h = cur;
            s16* previous_heights = prev;
            const s16* cell = &h[i];
            const s16 previous = previous_heights[i];
            const s16 height = *cell;
            const s16 left = cell[-1];
            const s16 right = cell[1];
            const s16 aboveHeight = h[x + (y - 1) * nx];
            const s16 belowHeight = h[x + (y + 1) * nx];
            int sum = aboveHeight + left + right + belowHeight;
            f32 f = damp * (a * height + c * sum - previous);
            int v = MAX((int)f, -32768);
            previous_heights[i] = MIN(v, 32767);
        }
    }
    s16* t = prev;
    prev = cur;
    cur = t;
}

// Adds 32767 times the amount to the height, converts to int and clamps to the signed 16-bit range.
void WaterPool::AddHeight(int x, int y, f32 amount) {
    s16* h = cur;
    int i = x + y * nx;
    int v = (int)(32767.0f * amount + h[i]);
    v = MAX(v, -32768);
    h[i] = MIN(v, 32767);
}


// Unused: no course has a rippling pool. A point would count as inside if it lay
// more than 0.1 units below the height of the grid origin and passed both horizontal
// tests. For each grid direction, take the dot product of the horizontal distance
// vector from the origin to the point with one grid step. Accept values from 0.5
// through the number of grid points in that direction minus 1.5, allowing a small
// rounding error at each end. The test omits division by the squared step length.
// Even on perpendicular axes, steps shorter than one unit admit more cells along
// that axis and longer steps admit fewer.
int WaterPool::ContainsPoint(const ValVec3* position) {
    int in = 0;
    V2C d;
    d.Set(position->x - origin.x, position->z - origin.z);
    f32 u = Dot2D(d.x, d.y, dxx, dxz);
    f32 v = Dot2D(d.x, d.y, dyx, dyz);
    int inside = 0;
    if (InRange(u, 0.5f, nx - 1.5f) && InRange(v, 0.5f, ny - 1.5f)) {
        inside = 1;
    }
    if (inside) {
        if (position->y < origin.y - 0.1f) {
            in = 1;
        }
    }
    return in;
}

// When the body's bottom is more than 0.1 below the pool surface and it moves horizontally, picks the cell at the
// front of its waterline along its horizontal velocity; for an inner cell, sets its height to -32768 and emits up to
// 10 splash particles (a quarter of the speed) there, moving with that velocity plus an upward kick and random spread.
void WaterPool::SplashBody(const ValVec3* position, const ValVec3* vel, f32 body_radius) {
    ValVec3 base ;
    ValVec3 pos ;
    ValVec3 w ;
    V2C d;
    V2C v;
    ValPoint q;
    ValPoint swapped_dir;
    // Skip unless the body's bottom is more than 0.1 below the surface, or if its horizontal speed is about 0;
    // find the entry cell, skipping border cells.
    if (position->y - body_radius > origin.y - 0.1f) {
        return;
    }
    d.Set(position->x - origin.x, position->z - origin.z);
    v.Set(vel->x, vel->z);
    f32 s2 = Len2(v.x, v.y);
    if (AbsFloat(s2) <= FLT_EPSILON) {
        return;
    }
    f32 dy = position->y - origin.y;
    f32 waterline_radius = sqrt(Sq(body_radius) - Sq(dy));
    f32 speed = sqrtf(Len2(v.x, v.y));
    f32 inv = 1.0f / speed;
    AddScaled(&q, &d, waterline_radius * inv, &v);
    // Cell indices only for unit steps (see ContainsPoint): shorter steps pick a cell nearer the origin, longer
    // ones a cell farther out.
    int gx = Round(Dot2D(q.x, q.y, dxx, dxz));
    int gy = Round(Dot2D(q.x, q.y, dyx, dyz));
    if (gx < 1 || gx >= nx - 1 || gy < 1 || gy >= ny - 1) {
        return;
    }
    // Set the hit cell of the current height grid to -32768 and emit min(speed / 4, 10) splash particles.
    cur[gx + gy * nx] = -32768;
    f32 swapped_x = v.y * inv;
    SetVec(&base, origin.x + q.x, origin.y + 0.25f, origin.z + q.y);
    swapped_dir.x = swapped_x;
    swapped_dir.y = v.x * inv;
    f32 a = 2.0f < 0.125f * speed ? 2.0f : 0.125f * speed;
    int n = (int)(0.25f * speed) < 10 ? (int)(0.25f * speed) : 10;
    for (int k = 0; k < n; k++) {
        SetVec(&pos, base.x + swapped_dir.x * EfxRandomFloat(-0.5f, 0.5f), base.y,
               base.z + swapped_dir.y * EfxRandomFloat(-0.5f, 0.5f));
        SetVec(&w, v.x + swapped_dir.x * (4.0f * EfxRandomFloat(-a, a)),
               (3.0f < (0.1f * speed) ? 3.0f : (0.1f * speed)) + 2.0f * EfxRandomFloat(0.0f, a),
               v.y + swapped_dir.y * (4.0f * EfxRandomFloat(-a, a)));
        EmitParticles(gSplashParticles, &pos, &w);
    }
}

// Emits one splash particle 0.5 above at, moving at the car's velocity plus kicks along its x axis (by the wheel's
// side) and its y axis (at most 5.0), with a random spin from 0 to M_PI that turns against the side.
static inline void SplashAtWheel(EfxCar* car, const ValVec3* wheel_pos, ValVec3& at) {
    at.y += 0.5f;
    f32 kick = 0.2f + 0.1f * (car->speed * (wheel_pos->x > 0.0f ? 1.0f : -1.0f));
    ValVec3 v;
    AddScaledVec3(&v, car->vel, car->m.rot.x, kick);
    f32 up = 0.2f + 0.1f * car->speed;
    up = MinF(5.0f, up);
    AddScaledVec3(&v, v, car->m.rot.y, up);
    f32 dir = wheel_pos->x > 0.0f ? 1.0f : -1.0f;
    EmitParticleTrail(gSplashParticles, &at, &v, -dir * EfxRandomFloat(0.0f, M_PI));
}

// When the wheel's world position is in the pool, emits one splash particle 0.5 above it, based on the car velocity
// plus kicks along rot.x and rot.y (at most 5.0f), with a random spin of 0 to M_PI, negative for wheels at x > 0.
void WaterPool::SplashWheel(EfxCar* car, int wheel) {
    const ValVec3* wheel_pos = &car->wheels[wheel].pos;
    ValVec3 at ;
    MulVecM(&at, wheel_pos, &car->m.rot);
    AddVec3(&at, at, car->m.pos);
    if (ContainsPoint(&at)) {
        SplashAtWheel(car, wheel_pos, at);
    }
}

// Sets corners 0 to 3 to origin, origin + right, origin + up and origin + right + up (right and up laid flat at y 0),
// center to the midpoint of corners 0 and 3, radius to its distance from corner 0, and loads the texture.
WaterShallow::WaterShallow(const PoolGeom* geometry, const char* texName) {
    ValVec3 r ;
    FromGround(&r, &geometry->right);
    ValVec3 u ;
    FromGround(&u, &geometry->up);
    corners[0].x = geometry->origin.x;
    corners[0].y = geometry->origin.y;
    corners[0].z = geometry->origin.z;
    AddVec3(&corners[1], corners[0], r);
    AddVec3(&corners[2], corners[0], u);
    AddVec3(&corners[3], corners[1], u);
    ValVec3 c ;
    SetVec(&c, corners[0].x + 0.5f * (corners[3].x - corners[0].x), corners[0].y + 0.5f * (corners[3].y - corners[0].y),
           corners[0].z + 0.5f * (corners[3].z - corners[0].z));
    center = c;
    radius = PSVECDistance(&corners[0], &center);
    tex = LoadTextureByName(texName, 0);
}

// Unused: no water2d.val ships, so no shallow is made. Forgets its texture.
WaterShallow::~WaterShallow(void) { gxForgetTexture(tex); }

// Draws the shallow's texture as a 4 vertex strip over its corners, with s and t from the camera-to-corner vector (y
// negated) mapped as in WaterPool::SetVertex and colour -1.
void WaterShallow::Draw(void) {
    BeginTexturedDrawWorld(tex);
    if (BeginStripDraw(4)) {
        ValVec3 eye = GetCameraMatrix()->pos;
        ValVec3* corner = corners;
        for (int i = 0; i < ARRAY_SIZE(corners); i++, corner++) {
            ValVec3 d ;
            SubtractVec3(&d, *corner, eye);
            ValVec3 r ;
            SetVec(&r, d.x, -d.y, d.z);
            PSVECNormalize(&r, &r);
            f32 m = 0.5f / (f32)sqrt(Sq(1.0f + r.y) + (Sq(r.x) + Sq(r.z)));
            AddStripDrawVertex(*corner, 0.5f + r.x * m, 0.5f + r.z * m, -1, i > 1);
        }
        EndStripDraw();
    }
    EndTexturedDraw();
}

// Does nothing when the car is farther from the shallow's center (in x and z) than its radius; otherwise calls
// SplashWheel for each wheel still on the car.
void WaterShallow::SplashCar(const EfxEntry* car_entry) {
    if (Sq(car_entry->car->m.pos.x - center.x) + Sq(car_entry->car->m.pos.z - center.z) > Sq(radius)) {
        return;
    }
    for (int w = 0; w < 4; w++) {
        if (!(car_entry->car->wheels[w].flags & 8)) {
            SplashWheel(car_entry->car, w);
        }
    }
}

// Requires squared camera distance below 22500 and the shallow's bounding sphere on screen.
int WaterShallow::IsVisible(void) {
    f32 far = 22500.0f;
    return GetSquaredDistanceToCamera(&center) < far && IsSphereOnScreen(&center, radius);
}

// Returns 1 when the point's x and z lie within the x and z extent of corners 0 and 3 and its y is below
// corners[0].y - 0.1f; else 0.
int WaterShallow::ContainsPoint(const ValVec3* position) {
    int in = 0;
    int inside = 0;
    if (InRange(position->x, MinF(corners[0].x, corners[3].x), MaxF(corners[0].x, corners[3].x)) &&
        InRange(position->z, MinF(corners[0].z, corners[3].z), MaxF(corners[0].z, corners[3].z))) {
        inside = 1;
    }
    if (inside) {
        if (position->y < corners[0].y - 0.1f) {
            in = 1;
        }
    }
    return in;
}

// When the wheel's world position is in the shallow, emits one splash particle 0.5 above it, based on the car velocity
// plus kicks along rot.x and rot.y (at most 5.0f), with a random spin of 0 to M_PI, negative for wheels at x > 0.
void WaterShallow::SplashWheel(EfxCar* car, int wheel) {
    const ValVec3* wheel_pos = &car->wheels[wheel].pos;
    ValVec3 at ;
    MulVecM(&at, wheel_pos, &car->m.rot);
    AddVec3(&at, at, car->m.pos);
    if (ContainsPoint(&at)) {
        SplashAtWheel(car, wheel_pos, at);
    }
}

// Not a game function: it stands in for the stripped code that made the editing interface.
int WaterCreateEditIface(void) {
    WaterIface* w = new WaterIface;
    return w->Unk14();
}

// Unused: nothing makes a WaterIface. Does nothing; ~WaterIface calls it.
void WaterIface::Close(void) {}

// Unused: nothing makes a WaterIface. Does nothing; OnBegin calls it.
void WaterIface::Begin(void) {}

// Unused: nothing makes a WaterIface. Does nothing; OnEnd calls it.
void WaterIface::End(void) {}
