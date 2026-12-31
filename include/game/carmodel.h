#ifndef GAME_CARMODEL_H
#define GAME_CARMODEL_H
// CarModel holds a truck's detail levels and draw passes. The world registers
// the model for animation and reads gCarModels for the second pass.

struct CarTint;
// A race car as the world draws it (carmodel.cpp): its LOD models, the dashboard gauges and needle sliders, the
// shadow LODs and the deform/x-ray state; gCarModels holds the eight. One declaration for every unit (port ODR
// work, 2026-11-16). NeedleSlider was carmodel.cpp's Slider (uiwidget.h's UI Slider owns that name).
#include "game/raceopts.h"
#include "game/common.h"
#include "game/animobj.h"

struct CarDesc;
struct CarDef;
struct Joint;
struct WheelMod;
struct CarDrawState;
struct CarLayout;
struct AnimSlot;
struct DriverModel;  // drivmod.cpp

struct GaugePair {
    // Key value: the key's first number x (scale - offset) + offset; only the never-run cockpit draw reads it.
    f32 val;    // offset 0x0
    // Gauge angle from the key position relative to the center. Drawing negates the interpolated angle for Z rotation.
    f32 angle;  // offset 0x4
};

// A needle bone driven by one float through a piecewise-linear value->angle table.
struct Gauge {
    // Starts the gauge with no joint and no source value pointer.
    Gauge(void) {
        bone = 0;
        src = 0;
    }
    ~Gauge(void);
    void ParseDefinition(ValueNode* node, s32 model, const char* name, f32 scale, f32 offset, const f32* source);
    void Draw(const ValMatrix* f);

    // Gauge joint rotated about Z by the negative interpolated angle. A missing gauge leaves it null.
    Joint* bone;           // offset 0x0
    // Unused lower clamp from the first converted key. US car chassis have no gauge keys.
    f32 min;               // offset 0x4
    // Unused upper clamp from the final key in file order. No US car supplies the angle table.
    f32 max;               // offset 0x8
    // Two to eight value and needle-angle pairs. The gauge interpolates between adjacent entries in file order.
    GaugePair pairs[8];    // offset 0xC
    // When the gauge exists, count stops at the first missing numbered key or eight pairs. Fewer than two panic.
    s32 count;             // offset 0x4C
    // Bound even for a missing gauge. No US dashboard creates the joint needed to read the pointed-to value.
    const f32* src;        // offset 0x50
};

// Source pointer, slopes and offsets for CarModel's speedoSlider. Converts speedXZ to two dashboard bone values.
struct NeedleSlider {
    // Points to the current speedXZ for the speedometer slider. Both output coordinates sample it on each calculation.
    const f32* src;  // offset 0x0
    // Speedometer slider Y slope in meters per m/s. A missing slider node zeros both Y coefficients.
    f32 ky;          // offset 0x4
    // Y at zero input on the line through val1 and val2. A missing slider node zeros both the intercept and slope.
    f32 by;          // offset 0x8
    // Speedometer slider Z slope in meters per m/s. A missing slider node zeros both Z coefficients.
    f32 kz;          // offset 0xC
    // Z at zero input after converting the two slider points. A missing slider node leaves the Z output at zero.
    f32 bz;          // offset 0x10
};

// CarModel detail table entry with a distance threshold and noMirror, rider and wheels flags.
struct LodEntry {
    // First limit above aspect-scaled distance wins, else last. US minimum 1 and view cap 1 fix the viewed car at 1.
    f32 dist;     // offset 0x0
    // A y in the detail mode asks for level 0 on all four spinning wheels when the view shows the body.
    u8 noMirror;  // offset 0x4
    // Always false. No US detail model has a neck or butt joint. Driver creation checks level 1 and returns null.
    u8 rider;     // offset 0x5
    // Each detail model is checked for a wheel joint. The chassis joint is created independently of this unused result.
    u8 wheels;    // offset 0x6
};

// CarModel bone surface range and mask. DrawBoneSurfs takes last - first entries from dents[first + 1].
struct BoneSurf {
    // The bone command starts at dents[first + 1] and takes last minus first vectors. The fallback sets first to zero.
    s32 first;  // offset 0x0
    // The dent command starts at first + 1 and sends last - first vectors. With no surface entries, last is numBones.
    s32 last;   // offset 0x4
    // Bone surface group mask intersected with the car's model flags. The first surface also gets any unclaimed bit 0.
    u32 mask;   // offset 0x8
};

#include "game/shadowlod.h"

// Animated car registered by CreateRaceCars. Holds the draw state pointer,
// detail levels, wheel models, gauges and shadow data.
class CarModel : public AnimObj {
public:
    CarModel(CarDesc* r, const CarDef* d);
    virtual ~CarModel(void);
    virtual void Draw(void);
    virtual void PostDraw(void);
    virtual void DrawShadow(void);
    virtual void Set(const AnimSlot* s);
    virtual void DrawSecondPass(void);
    int IsBoosting(void);
    void UpdateLodBasedOnDistance(void);
    f32 ApplyLightScale(void);
    int GetDrawPass(void);
    void DrawModels(u32 skip_pass);
    void DrawRider(void);
    void DrawBoneSurfs(void);
    void DrawWheels(void);
    void DrawViewDetails(void);
    void DrawEfxMesh(void);
    void DrawDashboardOverlay(void);
    void DrawXraySusp(void);
    s32 GetSecondLodModel(void);
    f32 GetWheelTireRadius(int wheel_index);
    void LoadDetails(const char* name, s32 x, s32 inst, const char* dir);
    void CreateWheels(CarDesc* r);
    void LoadEfxMesh(CarDesc* r, const char* name, const char* dir);
    void UnloadEfxMesh(void);
    void InitializeDashboardGauges(u8* data);

    // This car's draw state in the physics snapshot (InitializeDashboardGauges points it at data + offset); 0 before.
    CarDrawState* car;          // offset 0x3C
    // Car number from the CarDesc.
    s32 index;              // offset 0x40
    // Loaded model handles copied into drawModels. The unload loop uses these originals and the second LOD uses slot 1.
    s32 lodModels[16];      // offset 0x44
    // Initial draw list. Each loaded LOD handle is copied here and reset to -1 before the original is unloaded.
    s32 drawModels[16];     // offset 0x84
    // Never read or written by name; meaning unknown (s32 after drawModels).
    s32 unkC4;              // offset 0xC4
    // Owns this car's detail entries. The ghost path that would borrow another car's table is unused.
    LodEntry lodTable[16];  // offset 0xC8
    // Number of LOD entries read. A mirror index at or above this count falls back to count minus one.
    s32 numLods;            // offset 0x148
    // LoadDetails reads "mirror" and may lower minLod. No code reads mirrorLod after the cap at numLods - 1.
    s32 mirrorLod;          // offset 0x14C
    // "bonesurf_N" entries in bone.mvl or .val; when none, 1 that draws every bone with all groups.
    s32 numBoneSurfs;       // offset 0x150
    // Bone ranges and group masks. Range zero gets bit 0 if unclaimed. With no entries it covers every bone.
    BoneSurf boneSurfs[2];  // offset 0x154
    // Model handles by detail level. Uses drawModels here because the type S player model cannot be created.
    s32* models;            // offset 0x16C
    // Usually the local distance table. PlayerCarModel::Set uses the table of the car selected by the animation slot.
    LodEntry* lods;         // offset 0x170
    // Points to this car's numLods for the LOD search. The ghost car that would borrow another count is never built.
    s32* lodCount;          // offset 0x174
    // Cockpit model (<name>c.mod, else <name>0.mod); gauges bind to it, but only the never-run cockpit draw shows it.
    s32 chassis;            // offset 0x178
    // Dashboard wheel joint on the chassis. When drawWheel is set, steering turns it about Z before drawing.
    Joint* wheelBone;       // offset 0x17C
    // The chassis shift light joint is loaded and freed, but the dashboard draw flag 0x02 stays clear.
    Joint* shiftLight;      // offset 0x180
    // Driver model. DrawDriverModel returns early if the current LOD hides the rider or race flag 0x100 is set.
    DriverModel* rider;     // offset 0x184
    // Vehicle layout held for the bone count, axle wheel classes and chassis gauges.
    CarLayout* res;            // offset 0x188
    // Bound to horizontal speed with mph key conversion. The needle stays hidden because US cars omit speedometer.
    Gauge speedometer;      // offset 0x18C
    // No US chassis supplies the tachometer. The shift light also stays off because draw flags never include 2.
    Gauge tachometer;       // offset 0x1E0
    // Oil pressure would use unscaled keys. The missing chassis definition keeps Draw from sampling pressure.
    Gauge oilPressure;      // offset 0x234
    // US cars omit oil_temp_gauge, so no Fahrenheit keys are converted to kelvin for this needle.
    Gauge oilTemp;          // offset 0x288
    // Points at the draw state's water temperature. No US car supplies the joint definition needed to display it.
    Gauge waterTemp;        // offset 0x2DC
    // Bound to fuel, but the parser finds no fuel_gauge in US chassis data and leaves the joint null.
    Gauge fuel;             // offset 0x330
    // Uses a fixed 12.3 volts for every car. US data omits volt_gauge, so Draw skips the read.
    Gauge volts;            // offset 0x384
    // No US speedo_slider child. Zero slopes and intercepts keep the X components of vectors 4 and 5 at zero.
    NeedleSlider speedoSlider;    // offset 0x3D8
    u32 GetColor(void) const { return color; }
    // Driver color copied to the car record and effects car. DrawBoneSurfs also passes it with the dent vectors.
    s32 color;              // offset 0x3EC
    // Suspension model drawn with the car state and wheels. The xray_model setting defaults to xray.mod.
    struct XraySusp* xraySusp;  // offset 0x3F0
    // Enables the dashboard steering wheel by default. Only a PCAR reads the draw_player_wheel option.
    bool drawWheel;           // offset 0x3F4
    // First LOD within its distance limit, falling back to the last. The view car caps the result at 1 even above
    // minLod.
    s32 curLod;             // offset 0x3F8
    // Lower bound on the distance-selected detail index. The last level and the view car's cap of 1 can override it.
    s32 minLod;             // offset 0x3FC
    // Search backwards by distance. shadowRadius adds the first model's radius and its center's distance to the origin.
    ShadowLod shadows[16];  // offset 0x400
    // Loaded shadow count. Search runs backward by distance. The target car also needs the view's shadow flag.
    s32 numShadows;         // offset 0x480
    // First shadow model's radius plus the length of its center vector. Added to body shadow height before scaling.
    f32 shadowRadius;       // offset 0x484
    // Optional effects model. A handle of -1 skips it. LOD 2 uses only the suspension mask and higher indices skip it.
    s32 efxModel;           // offset 0x488
    // US effect meshes use point 1 for the camera X axis transformed into car space at detail levels 0 through 2.
    s32 facingPos;          // offset 0x48C
    // US meshes put the opposite camera direction at point 2 by negating the local facing vector.
    s32 facingNeg;          // offset 0x490
    // Number of bone vectors for the effects mesh draw, taken from meshPoints starting at index 1.
    s32 numEfxBones;        // offset 0x494
    // Mask for the scaled effects mesh at LOD 0 or 1 with flag 0x20 clear. Other effects draws use suspGroupMask.
    u32 groupMask;          // offset 0x498
    // At detail level 2 or with flag 0x20, US effect meshes draw only group mask 2. Higher levels skip the mesh.
    u32 suspGroupMask;      // offset 0x49C
    // Model and shadow frame. Set scales the rotation axes by k when abs(k - 1) exceeds FLT_EPSILON.
    ValMatrix scaled;           // offset 0x4A0
    // The draw state's scale, taken by Set: always 1 (CarBody::scale), so the frame is copied unscaled; wheels get it.
    f32 scale;              // offset 0x4D0
    // The four wheel models (CreateWheels, from the car's wheel class); Set poses them, the draws and shadows use them.
    WheelMod* wheels[4];        // offset 0x4D4
};

CarTint* GetCarLighting(void);
u32* GetCarDiffuseLightColor(void);
void InitAllDashboardGauges(void);

extern CarModel* gCarModels[kRaceCarSlots];  // the race's cars

// Ghost car model that uses LOD data selected by car index. CreateRaceCars has a type 'S'
// branch, but FindCarTypeMap calls GamePanic for 'S' before the switch.
class PlayerCarModel : public CarModel {
public:
    PlayerCarModel(CarDesc* r, CarDef* d);
    virtual ~PlayerCarModel(void);
    virtual void Set(const AnimSlot* s);
    virtual int vf28(void);
};

// Car i's model, or 0 past the last one.
inline CarModel* CarAt(int i) { return (u32)i < kRaceCarSlots ? gCarModels[i] : 0; }

#endif
