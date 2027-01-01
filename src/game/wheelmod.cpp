// The wheels on a truck can turn, spin and come off in a crash. The truck screen also uses these
// wheel models. Each axle names a wheel class that supplies dimensions, models and shadows.
// The 40 truck tables use six classes. Each has four levels of detail and two shadow models.
// During a race each truck registers four wheels. The camera's target gets the most detailed wheels
// when drawn. Other trucks use distance adjusted for the view. Each level says whether to show spin.
// An attached wheel uses the fast materials only for positive spin above 30 radians per second.
// When the model shows spin, it uses each wheel's own angle and reverses the sign on the right.
// A missing wheel stops drawing on the truck and keeps its last pose until the truck gets a wheel back.
// A loose wheel in play borrows the registered model for that truck and wheel position.
// It draws the most detailed version with the slow materials at the loose wheel's own pose.
// Its shadow uses the registered wheel's position for distance and the loose wheel's position for height.
// The truck screen uses separate front and rear models that do not occupy the race slots.
// Before releasing the shared classes the game checks that all registered wheels have been removed.
// Talks to: world, carmodel, caruimod, carbody, wheel, shadowvol, ground, model, res.
#include <math.h>
#include "game/shadowvol.h"
#include "game/ground.h"
#include "game/vec3_inl.h"

struct Remap;
#include "game/wheelmod.h"
#include "game/mrender.h"
#include "game/mem.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/modelinfo.h"
#include "game/res.h"
#include "game/world.h"
#include "game/model.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include "game/sunelev.h"
#include <new>
#include "game/rvec.h"
#include "game/cardrawwheel.h"
#include "game/remap.h"
#include "game/math_types.h"
#include "game/mathutil.h"
#include "game/units.h"


class AnimObj;




struct WheelLod {
    s32 slow[2];  // offset 0x0: left/right model, slow-spin remap
    s32 fast[2];  // offset 0x8: left/right model, fast-spin remap
    // Lod is used while the squared camera distance is under this; lod0 ships -1 (so 1), lod1 10, lod2 15.
    f32 dist2;    // offset 0x10
    u8 spin;      // offset 0x14: the lod's flags contain 'y'
};

#include "game/shadowlod.h"  // dist holds the squared distance here
#include "game/animslot.h"
#include "game/animobj.h"

struct WheelShadow {
    // Shadow volume models <model_base>1.mod on, with squared distances; each class has 2, at 0 and 10.
    ShadowLod lods[8];  // offset 0x0
    // Shadow lods loaded: 2 in every shipped class; 0 without a "shadow" child.
    s32 count;          // offset 0x40
    // Added to the height for the shadow volume length: "base_len", 1.4 in every class.
    f32 baseLen;        // offset 0x44
    // No shadow past this squared distance: "off_dist" (default 500), 250 in every class.
    f32 offDist2;       // offset 0x48
};

struct WheelClass {
    // The class and its .val file (Off_34 and others); 15 characters kept, matched ignoring case.
    char name[0x10];     // offset 0x0
    // Remap set 2i; no shipped class has a slow_remap child, so the slow models keep their textures.
    s32 slowRemap;       // offset 0x10
    // Remap set 2i + 1; every class's fast_remap swaps in blurred tire and tread textures.
    s32 fastRemap;       // offset 0x14
    // Half of "tire_diameter" (34 to 56 inches in the shipped classes), through In.
    f32 tireRadius;      // offset 0x18
    // Half of "rim_diameter" (16 inches, or 23 in one class), through In; never read.
    f32 rimRadius;       // offset 0x1C
    // The "width" (10 to 35 inches), through In; scale fits lod 0's model to it.
    f32 width;           // offset 0x20
    // Width over lod 0's model width (1 with no width); DrawLod scales rot.x by it.
    f32 scale;           // offset 0x24
    // Up to 8 from the "lod" child; every class has 4, and lod 0 loads lod 1's models (no _0 file ships).
    WheelLod lods[8];    // offset 0x28
    // Lods read, 4 in every class; a camera past the last lod's distance still gets the last.
    s32 numLods;         // offset 0xE8
    // Shadow models from the "shadow" child; every shipped class has one.
    WheelShadow shadow;  // offset 0xEC
};

// The wheel model this unit builds and draws (0x4C, alloc tag "wheel").


WheelClass* gWheelClasses;  // class table
s32 gWheelClassCount;          // classes loaded
WheelMod* gWheelMods[64];   // by car * 4 + wheel

void InitializeWheelClassTabs(void);
void FreeWheelClasses(void);
void ClearWheelModTable(void);
void CheckWheelsFreed(void);
WheelClass* FindOrLoadWheelClass(const char* name);
s32 GetWheelSlotIndex(s32 car, s32 index);
u32 CreateModelMaskFromState(u32 state);

// Initializes the wheel class tables, then clears the wheel mod table.
void InitWheelMods(void) {
    InitializeWheelClassTabs();
    ClearWheelModTable();
}

// Checks that all 64 wheel mod slots are empty before freeing the wheel classes.
void FreeWheelMods(void) {
    CheckWheelsFreed();
    FreeWheelClasses();
}

// Creates a registered wheel for one car and wheel index using the axle's wheel class.
WheelMod* CreateWheelMod(const char* cls, s32 car, s32 index) {
    return new ("wheel") WheelMod(cls, car, index);
}

// Deletes a wheel model; ~CarModel deletes its wheels with it.
void DeleteWheelMod(WheelMod* w) { delete w; }

// Runs the wheel model's destructor in place; CarUIModel::Unload unloads its front and rear wheels with it.
void UnloadWheelMod(WheelMod* w) { w->~WheelMod(); }

// sizeof(WheelMod); the CarUIModel constructor allocates its front and rear wheel buffers with it.
s32 GetWheelModSize(void) { return sizeof(WheelMod); }

// A detached wheel built in 'mem'.
WheelMod* CreateWheelModIn(const char* cls, void* mem) {
    return new (mem) WheelMod(cls);
}

// From a function the linker stripped (a heap-allocated detached wheel).
WheelMod* WheelModStripped0(const char* cls) { return new ("detached wheel") WheelMod(cls); }

// Adds the material remaps for 'model' listed in 't' to remap set 'remap'.
void AddMaterialRemapsForModel(const char* model, s32 remap, ValueNode* t) {
    ModelInfo* l = LoadModelInfo(model);
    for (int i = 0; i < l->nElems; i++) {
        const char* name = GetImageRefName(&l->elems[i]);
        if (t->Has(name)) {
            const char* to = t->GetValue(name);
            Remap r;
            memset(&r, 0, sizeof(Remap));
            strncpy(r.from, name, 0x10);
            r.from[0xF] = 0;
            strncpy(r.to, to, 0x10);
            r.to[0xF] = 0;
            r.inst = remap;
            AddModelRemaps(&r, 1);
        }
    }
    ReleaseModelInfo(l);
}

// Converts inch dimensions to tire and rim radii and full wheel width, then sets scale to 1.
void InitializeWheelDimensions(WheelClass* wheel_class, ValueNode* node) {
    wheel_class->tireRadius = In(node->GetFloat("tire_diameter")) / 2;
    wheel_class->rimRadius = In(node->GetFloat("rim_diameter")) / 2;
    wheel_class->width = In(node->GetFloat("width"));
    wheel_class->scale = 1.0f;
}

// Reads "lod0" to "lod7" from node until one is missing: each "<dist> <flags>" value gives a lod with dist2 = dist
// squared and spin when flags contain 'y' (a bad entry panics, naming file). numLods becomes the count read.
void ParseWheelLodEntries(WheelClass* wheel_class, ValueNode* node, const char* file) {
    WheelLod* lod = wheel_class->lods;
    int i;
    for (i = 0; i < 8; i++) {
        char key[0x20];
        sprintf(key, "lod%d", i);
        if (!node->Has(key)) {
            break;
        }
        f32 dist = 0.0f;
        char flags[0x20] = "n";
        if (sscanf(node->GetValue(key), "%f %s", &dist, flags) != 2) {
            GamePanic("wheelmod: bad lod entry in %s: %s", file, node->GetValue(key));
        }
        lod->dist2 = Sq(dist);
        lod->spin = strchr(flags, 'y') != 0;
        lod++;
    }
    wheel_class->numLods = i;
}

// Loads the left and right model of each lod from "base": "<base><i>L.mod" (or R), else "<base><i>.mod"; a missing
// lod 0 uses lod 1's files. Adds the "slow_remap"/"fast_remap" material remaps (skipped for lod 1 in that case), loads
// each model with the slow and the fast remap set, and with a width, sets scale to width over lod 0's box[1] - box[0].
void LoadWheelModelFiles(WheelClass* wheel_class, ValueNode* node) {
    const char* base = node->GetValue("base");
    int first = 0;
    for (int i = 0; i < wheel_class->numLods; i++) {
        for (int j = 0; j < 2; j++) {
            const char* sides[2] = {"L", "R"};
            char path[0x40];
            sprintf(path, "%s%d%s.mod", base, i, sides[j]);
            if (!ResourceExists(path)) {
                sprintf(path, "%s%d.mod", base, i);
            }
            if (!ResourceExists(path) && i == 0) {
                sprintf(path, "%s1%s.mod", base, sides[j]);
                if (!ResourceExists(path)) {
                    sprintf(path, "%s1.mod", base);
                }
                first = 1;
            }
            if (i != 1 || !first) {
                if (node->FindChild("slow_remap")) {
                    AddMaterialRemapsForModel(path, wheel_class->slowRemap, node->FindChild("slow_remap"));
                }
                if (node->FindChild("fast_remap")) {
                    AddMaterialRemapsForModel(path, wheel_class->fastRemap, node->FindChild("fast_remap"));
                }
            }
            wheel_class->lods[i].slow[j] = mrModelLoad(path, wheel_class->slowRemap, 0);
            wheel_class->lods[i].fast[j] = mrModelLoad(path, wheel_class->fastRemap, 0);
        }
    }
    if (!(FAbs(wheel_class->width) <= FLT_EPSILON)) {
        f32 b[6];
        GetModelBox(wheel_class->lods[0].slow[0], b);
        wheel_class->scale = wheel_class->width / (b[1] - b[0]);
    }
}

// With "model_base", loads "<model_base>1.mod" onward while they exist (up to 8), file n + 1 as lod n with dist
// "lod<n>" squared, then baseLen from "base_len" and offDist2 = "off_dist" (500) squared. Otherwise loads the one
// "model" at dist 0, with baseLen from "dist".
void LoadWheelShadowModels(WheelShadow* shadow, ValueNode* node) {
    if (node->Has("model_base")) {
        const char* base = node->GetValue("model_base");
        for (shadow->count = 0; shadow->count < 8; shadow->count++) {
            char path[0x40];
            char key[0x20];
            SafeSprintf(path, 0x40, "%s%d.mod", base, shadow->count + 1);
            SafeSprintf(key, 0x20, "lod%d", shadow->count);
            if (!ResourceExists(path)) {
                break;
            }
            shadow->lods[shadow->count].model = mrModelLoad(path, 0, 0);
            f32 d = node->GetFloat(key);
            shadow->lods[shadow->count].dist = Sq(d);
        }
        shadow->baseLen = node->GetFloat("base_len");
        f32 off = node->GetFloat("off_dist", 500.0f);
        shadow->offDist2 = Sq(off);
    } else {
        shadow->lods[0].model = mrModelLoad(node->GetValue("model"), 0, 0);
        shadow->lods[0].dist = 0.0f;
        shadow->count = 1;
        shadow->baseLen = node->GetFloat("dist");
    }
}

// Copies the name into the class and fills it from "<name>.val" (panicking "wheelmod: invalid wheel class '%s'" if
// missing): its "dimensions", "lod" and "model" children, then the "shadow" child's models, or shadow count 0 without.
void LoadWheelClassData(WheelClass* wheel_class, const char* name) {
    strncpy(wheel_class->name, name, 0x10);
    wheel_class->name[0xF] = 0;
    char file[0x20];
    sprintf(file, "%s.val", name);
    if (!ResourceExists(file)) {
        GamePanic("wheelmod: invalid wheel class '%s'", name);
    }
    ValueTable* t = LoadValueTable(file);
    InitializeWheelDimensions(wheel_class, t->FindChild("dimensions"));
    ParseWheelLodEntries(wheel_class, t->FindChild("lod"), file);
    LoadWheelModelFiles(wheel_class, t->FindChild("model"));
    if (t->HasChild("shadow")) {
        LoadWheelShadowModels(&wheel_class->shadow, t->FindChild("shadow"));
    } else {
        wheel_class->shadow.count = 0;
    }
    FreeValueTable(t);
}

// Returns the loaded wheel class whose name matches (ignoring case), else loads one into the next gWheelClasses slot.
WheelClass* FindOrLoadWheelClass(const char* name) {
    for (int i = 0; i < gWheelClassCount; i++) {
        if (!strcasecmp(gWheelClasses[i].name, name)) {
            return &gWheelClasses[i];
        }
    }
    WheelClass* c = &gWheelClasses[gWheelClassCount];
    gWheelClassCount++;
    LoadWheelClassData(c, name);
    return c;
}

// Allocates gWheelClasses (8 classes, none loaded) and clears each: empty name, remap sets 2i (slow) and 2i + 1
// (fast), every lod's models -1 with dist2 -1 and no spin, no lods and no shadow models.
void InitializeWheelClassTabs(void) {
    gWheelClasses = new ("wheelmod class tab") WheelClass[8];
    gWheelClassCount = 0;
    for (int i = 0; i < 8; i++) {
        WheelClass* c = &gWheelClasses[i];
        c->name[0] = 0;
        c->slowRemap = i * 2;
        c->fastRemap = i * 2 + 1;
        for (int l = 0; l < 8; l++) {
            for (int j = 0; j < 2; j++) {
                c->lods[l].slow[j] = -1;
                c->lods[l].fast[j] = -1;
            }
            c->lods[l].dist2 = -1.0f;
            c->lods[l].spin = 0;
        }
        c->numLods = 0;
        c->shadow.count = 0;
    }
}

// From a function the linker stripped.
void WheelModStripped(void) { GamePanic("wheelmod: can't change classes of an attached wheel"); }

// Unloads every loaded class's lod models (slow and fast, both sides, where not -1) and its shadow models, then
// deletes gWheelClasses and sets the class count to 0.
void FreeWheelClasses(void) {
    for (int i = 0; i < gWheelClassCount; i++) {
        WheelLod* lods = gWheelClasses[i].lods;
        for (int l = 0; l < gWheelClasses[i].numLods; l++) {
            for (int j = 0; j < 2; j++) {
                if (lods[l].slow[j] != -1) {
                    mrModelUnload(lods[l].slow[j]);
                }
                if (lods[l].fast[j] != -1) {
                    mrModelUnload(lods[l].fast[j]);
                }
            }
        }
        for (int k = 0; k < gWheelClasses[i].shadow.count; k++) {
            mrModelUnload(gWheelClasses[i].shadow.lods[k].model);
        }
    }
    delete[] gWheelClasses;
    gWheelClasses = 0;
    gWheelClassCount = 0;
}

// Finds or loads the named class, sets side 0 for wheel indices 0 and 2 (else 1), clears detached, sets an identity
// mtx and registers in gWheelMods by car and wheel index (panics on a duplicate).
WheelMod::WheelMod(const char* name, s32 car_index, s32 i) {
    cls = FindOrLoadWheelClass(name);
    int left = 0;
    state = 0;
    car = car_index;
    index = i;
    if (i == 0 || i == 2) {
        left = 1;
    }
    side = !left;
    detached = 0;
    mtx.Identity();
    Register();
}

// CreateWheelModIn constructs a detached wheel in caller storage.
// It has an identity transform and no car or wheel index yet.
WheelMod::WheelMod(const char* name) {
    cls = FindOrLoadWheelClass(name);
    state = 0;
    car = -1;
    index = -1;
    side = 0;
    detached = 1;
    mtx.Identity();
}

// Unregisters the wheel from its car and wheel slot only when it is not detached.
WheelMod::~WheelMod(void) {
    if (!detached) {
        Unregister();
    }
}

// Poses the wheel from 'wheel_state' in the car frame 'car_frame', scaled by 'scale'. A wheel knocked off the car
// (flag 8) only gets state 3, and mtx keeps its last pose on the car.
void WheelMod::PoseFromState(const CarDrawWheel* wheel_state, const ValMatrix* car_frame, f32 scale) {
    if (wheel_state->flags & 8) {
        state = 3;
        return;
    } else if (wheel_state->flags & 2) {
        state = 2;
    } else if (wheel_state->flags & 4) {
        state = 1;
    } else {
        state = 0;
    }
    if (wheel_state->angular_speed > 30.0f) {
        state |= 0x10;
    }
    ValVec3 pos = wheel_state->pos;
    pos.y += GetTireRadius();
    spin = wheel_state->angle;
    int left = index == 0 || index == 2;
    MulVec(&mtx.pos, &pos, &car_frame->rot.x);
    AddVec3(&mtx.pos, mtx.pos, car_frame->pos);
    mtx.rot = car_frame->rot;
    TurnEuler(&mtx.rot, RVec3(0.0f, 0.0f, wheel_state->camber_angle));
    TurnEuler(&mtx.rot, RVec3(0.0f, wheel_state->steer + (left ? 0.0f : M_PI), 0.0f));
    if (!(FAbs(scale - 1.0f) <= FLT_EPSILON)) {
        ScaleVector(&mtx.rot.x, mtx.rot.x, scale);
        ScaleVector(&mtx.rot.y, mtx.rot.y, scale);
        ScaleVector(&mtx.rot.z, mtx.rot.z, scale);
    }
}

// Skips state 3. Otherwise uses stored spin and selects LOD 0 when requested or a distance-based LOD.
void WheelMod::DrawSpinning(f32 unused, int lod0) {
    if (state != 3) {
        DrawLod(lod0 ? 0 : GetLODFromDistance(&mtx.pos), spin);
    }
}

// Skips state 3 and otherwise calls DrawLod at level zero with stored spin, ignoring the supplied angle.
void WheelMod::DrawLod0(f32 unused) {
    if (state != 3) {
        DrawLod(0, spin);
    }
}

// Draws the slow wheel for this side at LOD 0 in the supplied frame with the state-zero mask.
void WheelMod::DrawModel(const ValMatrix* wheel_frame) {
    DrawModelMasked(cls->lods[0].slow[side], wheel_frame, 0, CreateModelMaskFromState(0));
}

// Draws the wheel's shadow volume, of length baseLen + height, at mtx with the model of the highest lod whose dist is
// at most d2. Draws nothing when d2 exceeds offDist2, the wheel's state is 3, or no lod qualifies.
void WheelMod::DrawShadowLod(f32 d2, f32 height) {
    WheelShadow* shadow = &cls->shadow;
    if (d2 > shadow->offDist2 || state == 3) {
        return;
    }
    int i;
    for (i = shadow->count - 1; i >= 0 && d2 < shadow->lods[i].dist; i--) {
    }
    if (i < 0) {
        return;
    }
    DrawModelShadowVolume(shadow->lods[i].model, &mtx, -1, shadow->baseLen + height);
}

// Draws the first shadow model with the supplied frame and length when the wheel class has any shadow LODs.
void WheelMod::DrawShadow(const ValMatrix* wheel_frame, f32 length) {
    if (cls->shadow.count > 0) {
        DrawModelShadowVolume(cls->shadow.lods[0].model, wheel_frame, -1, length);
    }
}


// Draw a loose wheel's ground shadow, using the last level reached by the view-adjusted distance to the
// registered wheel, whose pose stays fixed while the truck is missing it. Draw only below the distance cutoff
// and when the loose wheel is above known ground. Add that height to the shadow's base length.
void WheelMod::DrawGroundShadow(const ValMatrix* wheel_frame, s16 hint) {
    WheelShadow* s = &cls->shadow;
    f32 zoom = GetViewAspectScale(-1);
    zoom = Sq(zoom);
    f32 d2 = GetSquaredDistanceToCamera(&mtx.pos);
    d2 *= zoom;
    int i;
    for (i = s->count - 1; i >= 0 && d2 < s->lods[i].dist; i--) {
    }
    if (d2 < s->offDist2 && i >= 0) {
        ValVec3 p = wheel_frame->pos;
        if (SnapToGroundKeepHint(&hint, &p) && wheel_frame->pos.y > p.y) {
            DrawModelShadowVolume(s->lods[i].model, wheel_frame, -1, s->baseLen + wheel_frame->pos.y - p.y);
        }
    }
}

// The wheel class's tire radius; 9 calls in carmodel.cpp, caruimod.cpp, wheelmod.cpp and xraysusp.cpp.
f32 WheelMod::GetTireRadius(void) { return cls->tireRadius; }

// Returns the first lod whose dist2 is above the squared camera distance of pos (times the squared view aspect scale),
// or numLods - 1 when none is.
int WheelMod::GetLODFromDistance(const ValVec3* pos) {
    f32 zoom = GetViewAspectScale(-1);
    zoom = Sq(zoom);
    f32 d2 = GetSquaredDistanceToCamera(pos);
    d2 *= zoom;
    for (int i = 0; i < cls->numLods; i++) {
        if (d2 < cls->lods[i].dist2) {
            return i;
        }
    }
    return cls->numLods - 1;
}

// Draws lod's slow or fast (bit 0x10 of state) model for the wheel's side at a copy of mtx, turned about x by
// spin_angle (negated except for wheel indices 0 and 2) when the lod has spin, with rot.x scaled by the class scale.
void WheelMod::DrawLod(int lod, f32 spin_angle) {
    int left = index == 0 || index == 2;
    u32 fast = (state >> 4) & 1;
    WheelLod* l = &cls->lods[lod];
    ValMatrix m = mtx;
    if (l->spin) {
        TurnEuler(&m.rot, RVec3(spin_angle * (left ? 1.0f : -1.0f), 0.0f, 0.0f));
    }
    f32 k = cls->scale;
    ScaleVector(&m.rot.x, m.rot.x, k);
    int model;
    if (fast) {
        model = l->fast[side];
    } else {
        model = l->slow[side];
    }
    DrawModelMasked(model, &m, 0, CreateModelMaskFromState(state));
}

// Empties the 64 wheel slots; InitWheelMods calls it.
void ClearWheelModTable(void) { memset(gWheelMods, 0, sizeof(gWheelMods)); }

// Calls GamePanic if any of the 64 wheel slots is still occupied.
void CheckWheelsFreed(void) {
    for (int i = 0; i < 64; i++) {
        if (gWheelMods[i]) {
            GamePanic("wheelmod: not all wheels deallocated!");
        }
    }
}

// The wheel model registered for a car's wheel, or 0; WheelAnim::Set binds loose wheels with it.
WheelMod* GetWheelMod(s32 car, s32 index) { return gWheelMods[GetWheelSlotIndex(car, index)]; }

// Stores this wheel at index + car * 4 if the slot is free. An occupied slot calls GamePanic.
void WheelMod::Register(void) {
    s32 i = GetWheelSlotIndex(car, index);
    if (gWheelMods[i]) {
        GamePanic("wheelmod: duplicate wheel entry: car %d, wheel %d", car, index);
    }
    gWheelMods[i] = this;
}

// Clears the slot at index + car * 4 if occupied. An empty slot calls GamePanic.
void WheelMod::Unregister(void) {
    s32 i = GetWheelSlotIndex(car, index);
    if (!gWheelMods[i]) {
        GamePanic("wheelmod: could not find wheel entry: car %d, wheel %d", car, index);
    }
    gWheelMods[i] = 0;
}

// Slot of a car's wheel in the wheel table (index + car * 4); GetWheelMod, Register and Unregister use it.
s32 GetWheelSlotIndex(s32 car, s32 index) { return index + car * 4; }

// Returns the model mask for a wheel state, ignoring the fast-spin bit 0x10: 0x101 for state 0, 0x102 for 1 and
// 0x200 for 2; any other state panics.
u32 CreateModelMaskFromState(u32 state) {
    u32 mask = -1;
    switch (state & ~0x10) {
    case 0:
        mask = 1;
        mask |= 0x100;
        break;
    case 1:
        mask = 2;
        mask |= 0x100;
        break;
    case 2:
        mask = 0x200;
        break;
    default:
        GamePanic("wheelmod: can't create model mask (invalid state %x)", state & ~0x10);
        break;
    }
    return mask;
}




// Binds to the message block, clears its slot, has no wheel yet and adds itself as a shadow caster.
WheelAnim::WheelAnim(const void* msg) {
    Bind(msg);
    memset(&slot, 0, sizeof(WheelPose));
    wheel = 0;
    RegisterShadowCaster(this);
}
