// WheelMod models (0x801EFF4C-0x801F1C24, "wheelmod"): wheel classes loaded from "<class>.val" (tire/rim
// diameter and width, up to 8 distance LODs of left/right models in slow- and fast-spin remaps, and a
// shadow), the wheels of each car (registered per car and wheel slot), their pose from the car's wheel
// state, LOD/shadow drawing, and an animation object that draws an attached car wheel. Names are
// guesses apart from the strings.
// Talks to: carmodel, model, res, world, ground.
#include <stdio.h>
#include <string.h>
#include "game/common.h"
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

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

extern "C" {
void DrawModelMasked(int model, const ValMatrix* mtx, int a, u32 mask);
void DrawModelShadowVolume(int model, const ValMatrix* frame, int a, f32 height);  // shadow
f32 GetSquaredDistanceToCamera(const ValVec3* point);  // squared distance to the camera
int SnapToGroundKeepHint(s16* hint, ValVec3* p);  // ground below
void RegisterShadowCaster(void* caster);
}

extern f32 __float_epsilon[];  // FLT_EPSILON

// A model's material list (LoadModelInfo).
struct MatList {
    s32 count;      // offset 0x0
    char* names;    // offset 0x4: 0x10 bytes each
};

extern "C" {
MatList* LoadModelInfo(const char* model);
void ReleaseModelInfo(MatList* model);
const char* GetImageRefName(const char* image_ref);
void AddModelRemaps(Remap* r, int count);
}

// A ValueNode without inline bodies (no weak copies here).
class WNode {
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
    virtual ValPoint GetPoint(const char* key);
    virtual ValPoint GetPointOr(const char* key, ValPoint def);
    virtual ValMatrix GetMatrix(const char* key);
    virtual ValMatrix GetMatrixOr(const char* key, const ValMatrix& def);
    virtual f32 GetReal(const char* key);
    virtual f32 GetRealOr(const char* key, f32 def);
    virtual int GetEnum(const char* key, const char* names);
    virtual f32 GetScale(const char* key, f32 t);
    virtual WNode* FindChild(const char* name);
};

class WTable {
public:
    virtual WNode* FindChild(const char* name);  // 0x8
    virtual WNode* GetChild(int index);          // 0xC
    virtual int HasChild(const char* name);      // 0x10
};

struct WheelLod {
    s32 slow[2];  // offset 0x0: left/right model, slow-spin remap
    s32 fast[2];  // offset 0x8: left/right model, fast-spin remap
    f32 dist2;    // offset 0x10
    u8 spin;      // offset 0x14: the lod's flags contain 'y'
};

#include "game/shadowlod.h"  // dist holds the squared distance here

struct WheelShadow {
    ShadowLod lods[8];  // offset 0x0
    s32 count;          // offset 0x40
    f32 baseLen;        // offset 0x44
    f32 offDist2;       // offset 0x48
};

struct WheelClass {
    char name[0x10];     // offset 0x0
    s32 slowRemap;       // offset 0x10
    s32 fastRemap;       // offset 0x14
    f32 tireRadius;      // offset 0x18
    f32 rimRadius;       // offset 0x1C
    f32 width;           // offset 0x20
    f32 scale;           // offset 0x24
    WheelLod lods[8];    // offset 0x28
    s32 numLods;         // offset 0xE8
    WheelShadow shadow;  // offset 0xEC
};

// The wheel model this unit builds and draws (0x4C, alloc tag "wheel"); class name unproven. Was named Wheel, the name of wheel.cpp's 0x1FC physics wheel.
struct WheelMod {
    WheelMod(const char* cls, s32 car, s32 index);
    WheelMod(const char* cls);
    ~WheelMod(void);

    WheelClass* cls;  // offset 0x0
    u32 state;        // offset 0x4: 3 = hidden, 0x10 = fast
    s32 car;          // offset 0x8
    s32 index;        // offset 0xC
    s32 side;         // offset 0x10: 0 left, 1 right
    u8 detached;      // offset 0x14
    ValMatrix mtx;    // offset 0x18
    f32 spin;         // offset 0x48
};

WheelClass* gWheelClasses;  // class table
s32 gWheelClassCount;          // classes loaded
WheelMod* gWheelMods[64];   // by car * 4 + wheel

extern "C" {

void InitializeWheelClassTabs(void);
void UnloadWheelLodModels(void);
void ClearWheelModTable(void);
void CheckWheelsFreed(void);
WheelClass* FindOrCreateWheel(const char* name);
void CheckWheelEntryDuplicate(WheelMod* w);
void ValidateWheelEntry(WheelMod* w);
int GetWheelLODFromDistance(WheelMod* w, const ValVec3* pos);
void RotateWheelForSpin(WheelMod* w, int lod, f32 spin);
s32 GetWheelSlotIndex(s32 car, s32 index);
u32 CreateModelMaskFromState(u32 state);
f32 GetTireRadius(WheelMod* w);
void DrawWheelModel(WheelMod* wheel, const ValMatrix* wheel_frame);
void DrawWheelGroundShadow(WheelMod* wheel, const ValMatrix* wheel_frame, s16 hint);
WheelMod* GetWheelMod(s32 car, s32 index);

void InitWheelMods(void) {
    InitializeWheelClassTabs();
    ClearWheelModTable();
}

void FreeWheelMods(void) {
    CheckWheelsFreed();
    UnloadWheelLodModels();
}

WheelMod* CreateWheelMod(const char* cls, s32 car, s32 index) {
    return new ("wheel") WheelMod(cls, car, index);
}

void DeleteWheelMod(WheelMod* w) { delete w; }

void UnloadWheelMod(WheelMod* w) { w->~WheelMod(); }

s32 GetWheelModSize(void) { return sizeof(WheelMod); }

// A detached wheel built in 'mem'.
WheelMod* CreateWheelModIn(const char* cls, WheelMod* mem) {
    return new (mem) WheelMod(cls);
}

// From a function the linker stripped (a heap-allocated detached wheel).
WheelMod* WheelModStripped0(const char* cls) { return new ("detached wheel") WheelMod(cls); }

// Adds the material remaps for 'model' listed in 't' to remap set 'remap'.
void AddMaterialRemapsForModel(const char* model, s32 remap, WNode* t) {
    MatList* l = LoadModelInfo(model);
    for (int i = 0; i < l->count; i++) {
        const char* name = GetImageRefName(l->names + i * 0x10);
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

void InitializeWheelDimensions(WheelClass* wheel_class, WNode* node) {
    wheel_class->tireRadius = In(node->GetFloat("tire_diameter")) / 2;
    wheel_class->rimRadius = In(node->GetFloat("rim_diameter")) / 2;
    wheel_class->width = In(node->GetFloat("width"));
    wheel_class->scale = 1.0f;
}

void ParseWheelLodEntries(WheelClass* wheel_class, WNode* node, const char* file) {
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
        lod->dist2 = dist * dist;
        lod->spin = strchr(flags, 'y') != 0;
        lod++;
    }
    wheel_class->numLods = i;
}

void LoadWheelModelFiles(WheelClass* wheel_class, WNode* node) {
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
    if (!((f32)__fabs(wheel_class->width) <= __float_epsilon[0])) {
        f32 b[6];
        GetModelBox(wheel_class->lods[0].slow[0], b);
        wheel_class->scale = wheel_class->width / (b[1] - b[0]);
    }
}

void LoadWheelShadowModels(WheelShadow* shadow, WNode* node) {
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
            shadow->lods[shadow->count].dist = d * d;
        }
        shadow->baseLen = node->GetFloat("base_len");
        f32 off = node->GetFloat("off_dist", 500.0f);
        shadow->offDist2 = off * off;
    } else {
        shadow->lods[0].model = mrModelLoad(node->GetValue("model"), 0, 0);
        shadow->lods[0].dist = 0.0f;
        shadow->count = 1;
        shadow->baseLen = node->GetFloat("dist");
    }
}

void LoadWheelClassData(WheelClass* wheel_class, const char* name) {
    strncpy(wheel_class->name, name, 0x10);
    wheel_class->name[0xF] = 0;
    char file[0x20];
    sprintf(file, "%s.val", name);
    if (!ResourceExists(file)) {
        GamePanic("wheelmod: invalid wheel class '%s'", name);
    }
    WTable* t = (WTable*)LoadValueTable(file);
    InitializeWheelDimensions(wheel_class, t->FindChild("dimensions"));
    ParseWheelLodEntries(wheel_class, t->FindChild("lod"), file);
    LoadWheelModelFiles(wheel_class, t->FindChild("model"));
    if (t->HasChild("shadow")) {
        LoadWheelShadowModels(&wheel_class->shadow, t->FindChild("shadow"));
    } else {
        wheel_class->shadow.count = 0;
    }
    FreeValueTable((ValueTable*)t);
}

WheelClass* FindOrCreateWheel(const char* name) {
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

void UnloadWheelLodModels(void) {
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

}  // extern "C"

WheelMod::WheelMod(const char* name, s32 car_index, s32 i) {
    cls = FindOrCreateWheel(name);
    int left = 0;
    state = left;
    car = car_index;
    index = i;
    if (i == 0 || i == 2) {
        left = 1;
    }
    side = !left;
    detached = 0;
    mtx.Identity();
    CheckWheelEntryDuplicate(this);
}

WheelMod::WheelMod(const char* name) {
    cls = FindOrCreateWheel(name);
    state = 0;
    car = -1;
    index = -1;
    side = 0;
    detached = 1;
    mtx.Identity();
}

WheelMod::~WheelMod(void) {
    if (!detached) {
        ValidateWheelEntry(this);
    }
}

extern "C" {




// Poses wheel 'w' from its state 's' in the car frame 'm', scaled by 'scale'.
void PoseWheelFromState(WheelMod* wheel, const CarDrawWheel* state, const ValMatrix* car_frame, f32 scale) {
    if (state->flags & 8) {
        wheel->state = 3;
        return;
    } else if (state->flags & 2) {
        wheel->state = 2;
    } else if (state->flags & 4) {
        wheel->state = 1;
    } else {
        wheel->state = 0;
    }
    if (state->load > 30.0f) {
        wheel->state |= 0x10;
    }
    ValVec3 pos = *(const ValVec3*)state->pos;
    pos.y += GetTireRadius(wheel);
    wheel->spin = state->spin;
    int left = wheel->index == 0 || wheel->index == 2;
    MulVec(&wheel->mtx.origin, &pos, &car_frame->basis.x);
    wheel->mtx.origin.x += car_frame->origin.x;
    wheel->mtx.origin.y += car_frame->origin.y;
    wheel->mtx.origin.z += car_frame->origin.z;
    wheel->mtx.basis = car_frame->basis;
    Mat3 r;
    Mat3FromEuler(&r, RVec3(0.0f, 0.0f, state->v18));
    Mat3Mul(&wheel->mtx.basis, &r, &wheel->mtx.basis);
    Mat3 r2;
    Mat3FromEuler(&r2, RVec3(0.0f, state->steer + (left ? 0.0f : 3.1415927f), 0.0f));
    Mat3Mul(&wheel->mtx.basis, &r2, &wheel->mtx.basis);
    if (!((f32)__fabs(scale - 1.0f) <= __float_epsilon[0])) {
        wheel->mtx.basis.x.x *= scale;
        wheel->mtx.basis.x.y *= scale;
        wheel->mtx.basis.x.z *= scale;
        wheel->mtx.basis.y.x *= scale;
        wheel->mtx.basis.y.y *= scale;
        wheel->mtx.basis.y.z *= scale;
        wheel->mtx.basis.z.x *= scale;
        wheel->mtx.basis.z.y *= scale;
        wheel->mtx.basis.z.z *= scale;
    }
}

void DrawSpinningWheel(WheelMod* w, f32 unused, int lod0) {
    if (w->state != 3) {
        RotateWheelForSpin(w, lod0 ? 0 : GetWheelLODFromDistance(w, &w->mtx.origin), w->spin);
    }
}

void UpdateWheelSpin(WheelMod* w, f32 unused) {
    if (w->state != 3) {
        RotateWheelForSpin(w, 0, w->spin);
    }
}

void DrawWheelModel(WheelMod* wheel, const ValMatrix* wheel_frame) {
    DrawModelMasked(wheel->cls->lods[0].slow[wheel->side], wheel_frame, 0, CreateModelMaskFromState(0));
}

void DrawWheelShadowLod(WheelMod* wheel, f32 d2, f32 height) {
    WheelShadow* shadow = &wheel->cls->shadow;
    if (d2 > shadow->offDist2 || wheel->state == 3) {
        return;
    }
    int i;
    for (i = shadow->count - 1; i >= 0 && d2 < shadow->lods[i].dist; i--) {
    }
    if (i < 0) {
        return;
    }
    DrawModelShadowVolume(shadow->lods[i].model, &wheel->mtx, -1, shadow->baseLen + height);
}

void DrawWheelShadow(WheelMod* wheel, const ValMatrix* wheel_frame, f32 height) {
    if (wheel->cls->shadow.count > 0) {
        DrawModelShadowVolume(wheel->cls->shadow.lods[0].model, wheel_frame, -1, height);
    }
}


void DrawWheelGroundShadow(WheelMod* wheel, const ValMatrix* wheel_frame, s16 hint) {
    WheelShadow* s = &wheel->cls->shadow;
    f32 zoom = GetViewAspectScale(-1);
    zoom = zoom * zoom;
    f32 d2 = GetSquaredDistanceToCamera(&wheel->mtx.origin);
    d2 *= zoom;
    int i;
    for (i = s->count - 1; i >= 0 && d2 < s->lods[i].dist; i--) {
    }
    if (d2 < s->offDist2 && i >= 0) {
        ValVec3 p = wheel_frame->origin;
        if (SnapToGroundKeepHint(&hint, &p) && wheel_frame->origin.y > p.y) {
            DrawModelShadowVolume(s->lods[i].model, wheel_frame, -1, s->baseLen + wheel_frame->origin.y - p.y);
        }
    }
}

f32 GetTireRadius(WheelMod* w) { return w->cls->tireRadius; }

int GetWheelLODFromDistance(WheelMod* w, const ValVec3* pos) {
    f32 zoom = GetViewAspectScale(-1);
    zoom = zoom * zoom;
    f32 d2 = GetSquaredDistanceToCamera(pos);
    d2 *= zoom;
    for (int i = 0; i < w->cls->numLods; i++) {
        if (d2 < w->cls->lods[i].dist2) {
            return i;
        }
    }
    return w->cls->numLods - 1;
}

void RotateWheelForSpin(WheelMod* w, int lod, f32 spin) {
    int left = w->index == 0 || w->index == 2;
    u32 fast = (w->state >> 4) & 1;
    WheelLod* l = &w->cls->lods[lod];
    ValMatrix m = w->mtx;
    if (l->spin) {
        Mat3 r;
        Mat3FromEuler(&r, RVec3(spin * (left ? 1.0f : -1.0f), 0.0f, 0.0f));
        Mat3Mul(&m.basis, &r, &m.basis);
    }
    f32 k = w->cls->scale;
    m.basis.x.x *= k;
    m.basis.x.y *= k;
    m.basis.x.z *= k;
    int model;
    if (fast) {
        model = l->fast[w->side];
    } else {
        model = l->slow[w->side];
    }
    DrawModelMasked(model, &m, 0, CreateModelMaskFromState(w->state));
}

void ClearWheelModTable(void) { memset(gWheelMods, 0, sizeof(gWheelMods)); }

void CheckWheelsFreed(void) {
    for (int i = 0; i < 64; i++) {
        if (gWheelMods[i]) {
            GamePanic("wheelmod: not all wheels deallocated!");
        }
    }
}

WheelMod* GetWheelMod(s32 car, s32 index) { return gWheelMods[GetWheelSlotIndex(car, index)]; }

void CheckWheelEntryDuplicate(WheelMod* w) {
    s32 i = GetWheelSlotIndex(w->car, w->index);
    if (gWheelMods[i]) {
        GamePanic("wheelmod: duplicate wheel entry: car %d, wheel %d", w->car, w->index);
    }
    gWheelMods[i] = w;
}

void ValidateWheelEntry(WheelMod* w) {
    s32 i = GetWheelSlotIndex(w->car, w->index);
    if (!gWheelMods[i]) {
        GamePanic("wheelmod: could not find wheel entry: car %d, wheel %d", w->car, w->index);
    }
    gWheelMods[i] = 0;
}

s32 GetWheelSlotIndex(s32 car, s32 index) { return index + car * 4; }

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

}  // extern "C"

#include "game/animslot.h"

class WObj {
public:
    virtual ~WObj(void) {}
    virtual void Update(void) {}    // 0xC
    virtual void Draw(void) = 0;    // 0x10
    virtual void PostDraw(void) {}  // 0x14
};

class AnimObj : public WObj {
public:
    AnimObj(void);
    virtual ~AnimObj(void) {}
    virtual void Draw(void) = 0;
    virtual f32 Depth(void);
    virtual void DrawShadow(void);
    virtual void Set(const AnimSlot* s);
    void Bind(const char* name);
    s16 Flags(void);

    ValMatrix frame;  // offset 0x4
    s32 offset;       // offset 0x34
    s16 flags;        // offset 0x38
};

// The animation slot of a wheel: the frame plus the car and wheel it belongs to.
// Unit-local (port ODR: other units define a different WheelSlot).
namespace {
struct WheelSlot {
    ValMatrix frame;  // offset 0x0
    s16 flags;        // offset 0x30
    s32 car;          // offset 0x34
    s32 index;        // offset 0x38
    f32 f3C;          // offset 0x3C
    u8 attached;      // offset 0x40
};
}  // namespace

class WheelAnim : public AnimObj {
public:
    WheelAnim(const char* name);
    virtual ~WheelAnim(void);
    virtual void Draw(void);
    virtual void DrawShadow(void);
    virtual void Set(const AnimSlot* anim_slot);
    WheelSlot slot;  // offset 0x3C
    WheelMod* wheel;    // offset 0x80
};

WheelAnim::WheelAnim(const char* name) {
    Bind(name);
    memset(&slot, 0, sizeof(WheelSlot));
    wheel = 0;
    RegisterShadowCaster(this);
}

WheelAnim::~WheelAnim(void) {}

void WheelAnim::Draw(void) {
    if (wheel) {
        DrawWheelModel(wheel, &frame);
    }
}

void WheelAnim::DrawShadow(void) {
    if (wheel) {
        DrawWheelGroundShadow(wheel, &frame, Flags());
    }
}

void WheelAnim::Set(const AnimSlot* anim_slot) {
    AnimObj::Set(anim_slot);
    slot = *(const WheelSlot*)anim_slot;
    if (slot.attached) {
        wheel = GetWheelMod(slot.car, slot.index);
    } else {
        wheel = 0;
    }
}
