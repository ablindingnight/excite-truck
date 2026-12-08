// WheelMod models (0x801EFF4C-0x801F1C24, "wheelmod"): wheel classes loaded from "<class>.val" (tire/rim
// diameter and width, up to 8 distance LODs of left/right models in slow- and fast-spin remaps, and a
// shadow), the wheels of each car (registered per car and wheel slot), their pose from the car's wheel
// state, LOD/shadow drawing, and an animation object that draws an attached car wheel. Names are
// guesses apart from the strings.
#include "game/common.h"
#include "game/cardrawwheel.h"
#include "game/remap.h"
#include "game/math_types.h"
#include "game/mathutil.h"

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

extern "C" {
void* memset(void* p, int c, u32 n);
char* strncpy(char* d, const char* s, u32 n);
char* strchr(const char* s, int c);
int strcasecmp(const char* a, const char* b);
int sprintf(char* buf, const char* fmt, ...);
int sscanf(const char* s, const char* fmt, ...);
int SafeSprintf(char* buf, int size, const char* fmt, ...);  // snprintf
int ResourceExists(const char* name);                            // file exists
ValueTable* LoadValueTable(const char* name);                    // load a .val
void FreeValueTable(ValueTable* t);
void fn_802E317C(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
int mrModelLoad(const char* name, int remap, int b);  // load a model
void mrModelUnload(int model);
void DrawModelMasked(int model, const ValMatrix* m, int a, u32 mask);
void DrawModelShadowVolume(int model, const ValMatrix* m, int a, f32 height);  // shadow
void GetModelBox(int model, f32* bounds);
f32 GetSquaredDistanceToCamera(const ValVec3* p);  // squared distance to the camera
f32 GetViewAspectScale(int view);          // zoom
int SnapToGroundKeepHint(s16* hint, ValVec3* p);  // ground below
void fn_80297988(void* obj);
}

extern f32 __float_epsilon[];  // FLT_EPSILON

// A model's material list (LoadModelInfo).
struct MatList {
    s32 count;      // offset 0x0
    char* names;    // offset 0x4: 0x10 bytes each
};

extern "C" {
MatList* LoadModelInfo(const char* model);
void ReleaseModelInfo(MatList* l);
const char* fn_802C9C24(const char* name);
void AddModelRemaps(Remap* r, int n);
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
    virtual s32 GetIntValue2(const char* key);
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
    WheelClass* cls;  // offset 0x0
    u32 state;        // offset 0x4: 3 = hidden, 0x10 = fast
    s32 car;          // offset 0x8
    s32 index;        // offset 0xC
    s32 side;         // offset 0x10: 0 left, 1 right
    u8 detached;      // offset 0x14
    ValMatrix mtx;    // offset 0x18
    f32 spin;         // offset 0x48
};

static inline void Identity(ValMatrix* m) {
    m->basis[0].x = 1.0f;
    m->basis[0].y = 0.0f;
    m->basis[0].z = 0.0f;
    m->basis[1].x = 0.0f;
    m->basis[1].y = 1.0f;
    m->basis[1].z = 0.0f;
    m->basis[2].x = 0.0f;
    m->basis[2].y = 0.0f;
    m->basis[2].z = 1.0f;
    m->origin.x = 0.0f;
    m->origin.y = 0.0f;
    m->origin.z = 0.0f;
}

ModuleTag lbl_8055EBE0;
extern const f32 lbl_8055EBE8 = DegToRad(45.0f);
WheelClass* gWheelClasses;  // class table
s32 gWheelClassCount;          // classes loaded
WheelMod* gWheelMods[64];   // by car * 4 + wheel

extern "C" {

void InitializeWheelClassTabs(void);
void UnloadWheelLodModels(void);
void ClearWheelModTable(void);
void CheckWheelsFreed(void);
WheelMod* InitializeWheelModule(WheelMod* w, const char* cls, s32 car, s32 index);
WheelMod* InitializeWheelModuleState(WheelMod* w, const char* cls);
WheelMod* DestroyWheelMod(WheelMod* w, int del);
WheelClass* FindOrCreateWheel(const char* name);
void CheckWheelEntryDuplicate(WheelMod* w);
void ValidateWheelEntry(WheelMod* w);
int GetWheelLODFromDistance(WheelMod* w, const ValVec3* pos);
void RotateWheelForSpin(WheelMod* w, int lod, f32 spin);
s32 GetWheelSlotIndex(s32 car, s32 index);
u32 CreateModelMaskFromState(u32 state);
f32 GetTireRadius(WheelMod* w);
void DrawWheelModel(WheelMod* w, const ValMatrix* m);
void DrawWheelGroundShadow(WheelMod* w, const ValMatrix* m, s16 hint);
WheelMod* GetWheelMod(s32 car, s32 index);

void fn_801EFF4C(void) {
    InitializeWheelClassTabs();
    ClearWheelModTable();
}

void FreeWheelMods(void) {
    CheckWheelsFreed();
    UnloadWheelLodModels();
}

WheelMod* CreateWheelMod(const char* cls, s32 car, s32 index) {
    WheelMod* w = (WheelMod*)operator new(sizeof(WheelMod), "wheel");
    if (w) {
        w = InitializeWheelModule(w, cls, car, index);
    }
    return w;
}

void fn_801EFFF8(WheelMod* w) { DestroyWheelMod(w, 1); }

void UnloadWheelMod(WheelMod* w) { DestroyWheelMod(w, -1); }

s32 GetWheelModSize(void) { return sizeof(WheelMod); }

// A detached wheel built in 'mem'.
WheelMod* CreateWheelModIn(const char* cls, WheelMod* mem) {
    if (mem) {
        mem = InitializeWheelModuleState(mem, cls);
    }
    return mem;
}

// From a function the linker stripped (a heap-allocated detached wheel).
WheelMod* WheelModStripped0(const char* cls) { return CreateWheelModIn(cls, (WheelMod*)operator new(sizeof(WheelMod), "detached wheel")); }

// Adds the material remaps for 'model' listed in 't' to remap set 'remap'.
void AddMaterialRemapsForModel(const char* model, s32 remap, WNode* t) {
    MatList* l = LoadModelInfo(model);
    for (int i = 0; i < l->count; i++) {
        const char* name = fn_802C9C24(l->names + i * 0x10);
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

void InitializeWheelDimensions(WheelClass* c, WNode* t) {
    c->tireRadius = 0.0254f * t->GetFloat("tire_diameter") / 2;
    c->rimRadius = 0.0254f * t->GetFloat("rim_diameter") / 2;
    c->width = 0.0254f * t->GetFloat("width");
    c->scale = 1.0f;
}

void ParseWheelLodEntries(WheelClass* c, WNode* t, const char* file) {
    WheelLod* lod = c->lods;
    int i;
    for (i = 0; i < 8; i++) {
        char key[0x20];
        sprintf(key, "lod%d", i);
        if (!t->Has(key)) {
            break;
        }
        f32 dist = 0.0f;
        char flags[0x20] = "n";
        if (sscanf(t->GetValue(key), "%f %s", &dist, flags) != 2) {
            fn_802E317C("wheelmod: bad lod entry in %s: %s", file, t->GetValue(key));
        }
        lod->dist2 = dist * dist;
        lod->spin = strchr(flags, 'y') != 0;
        lod++;
    }
    c->numLods = i;
}

void LoadWheelModelFiles(WheelClass* c, WNode* t) {
    const char* base = t->GetValue("base");
    int first = 0;
    for (int i = 0; i < c->numLods; i++) {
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
                if (t->FindChild("slow_remap")) {
                    AddMaterialRemapsForModel(path, c->slowRemap, t->FindChild("slow_remap"));
                }
                if (t->FindChild("fast_remap")) {
                    AddMaterialRemapsForModel(path, c->fastRemap, t->FindChild("fast_remap"));
                }
            }
            c->lods[i].slow[j] = mrModelLoad(path, c->slowRemap, 0);
            c->lods[i].fast[j] = mrModelLoad(path, c->fastRemap, 0);
        }
    }
    if (!((f32)__fabs(c->width) <= __float_epsilon[0])) {
        f32 b[6];
        GetModelBox(c->lods[0].slow[0], b);
        c->scale = c->width / (b[1] - b[0]);
    }
}

void LoadWheelShadowModels(WheelShadow* s, WNode* t) {
    if (t->Has("model_base")) {
        const char* base = t->GetValue("model_base");
        for (s->count = 0; s->count < 8; s->count++) {
            char path[0x40];
            char key[0x20];
            SafeSprintf(path, 0x40, "%s%d.mod", base, s->count + 1);
            SafeSprintf(key, 0x20, "lod%d", s->count);
            if (!ResourceExists(path)) {
                break;
            }
            s->lods[s->count].model = mrModelLoad(path, 0, 0);
            f32 d = t->GetFloat(key);
            s->lods[s->count].dist = d * d;
        }
        s->baseLen = t->GetFloat("base_len");
        f32 off = t->GetFloat("off_dist", 500.0f);
        s->offDist2 = off * off;
    } else {
        s->lods[0].model = mrModelLoad(t->GetValue("model"), 0, 0);
        s->lods[0].dist = 0.0f;
        s->count = 1;
        s->baseLen = t->GetFloat("dist");
    }
}

void LoadWheelClassData(WheelClass* c, const char* name) {
    strncpy(c->name, name, 0x10);
    c->name[0xF] = 0;
    char file[0x20];
    sprintf(file, "%s.val", name);
    if (!ResourceExists(file)) {
        fn_802E317C("wheelmod: invalid wheel class '%s'", name);
    }
    WTable* t = (WTable*)LoadValueTable(file);
    InitializeWheelDimensions(c, t->FindChild("dimensions"));
    ParseWheelLodEntries(c, t->FindChild("lod"), file);
    LoadWheelModelFiles(c, t->FindChild("model"));
    if (t->HasChild("shadow")) {
        LoadWheelShadowModels(&c->shadow, t->FindChild("shadow"));
    } else {
        c->shadow.count = 0;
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
void WheelModStripped(void) { fn_802E317C("wheelmod: can't change classes of an attached wheel"); }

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

WheelMod* InitializeWheelModule(WheelMod* w, const char* cls, s32 car, s32 index) {
    w->cls = FindOrCreateWheel(cls);
    int left = 0;
    w->state = left;
    w->car = car;
    w->index = index;
    if (index == 0 || index == 2) {
        left = 1;
    }
    w->side = !left;
    w->detached = 0;
    Identity(&w->mtx);
    CheckWheelEntryDuplicate(w);
    return w;
}

WheelMod* InitializeWheelModuleState(WheelMod* w, const char* cls) {
    w->cls = FindOrCreateWheel(cls);
    w->state = 0;
    w->car = -1;
    w->index = -1;
    w->side = 0;
    w->detached = 1;
    Identity(&w->mtx);
    return w;
}

WheelMod* DestroyWheelMod(WheelMod* w, int del) {
    if (w) {
        if (!w->detached) {
            ValidateWheelEntry(w);
        }
        if (del > 0) {
            operator delete(w);
        }
    }
    return w;
}


static inline void MulVec(ValVec3* out, const ValVec3* in, const ValVec3* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m[0].x, in->y, m[1].x, in->z, m[2].x);
        f32 y = Dot3(in->x, m[0].y, in->y, m[1].y, in->z, m[2].y);
        f32 z = Dot3(in->x, m[0].z, in->y, m[1].z, in->z, m[2].z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m[0].x, in->y, m[1].x, in->z, m[2].x);
        out->y = Dot3(in->x, m[0].y, in->y, m[1].y, in->z, m[2].y);
        out->z = Dot3(in->x, m[0].z, in->y, m[1].z, in->z, m[2].z);
    }
}


static inline void AddVec(ValVec3* v, const ValVec3* a) {
    v->x += a->x;
    v->y += a->y;
    v->z += a->z;
}

// Poses wheel 'w' from its state 's' in the car frame 'm', scaled by 'scale'.
void PoseWheelFromState(WheelMod* w, const CarDrawWheel* s, const ValMatrix* m, f32 scale) {
    if (s->flags & 8) {
        w->state = 3;
        return;
    } else if (s->flags & 2) {
        w->state = 2;
    } else if (s->flags & 4) {
        w->state = 1;
    } else {
        w->state = 0;
    }
    if (s->load > 30.0f) {
        w->state |= 0x10;
    }
    ValVec3 pos = *(const ValVec3*)s->pos;
    pos.y += GetTireRadius(w);
    w->spin = s->spin;
    int left = w->index == 0 || w->index == 2;
    MulVec(&w->mtx.origin, &pos, m->basis);
    w->mtx.origin.x += m->origin.x;
    w->mtx.origin.y += m->origin.y;
    w->mtx.origin.z += m->origin.z;
    *(Mat3*)w->mtx.basis = *(const Mat3*)m->basis;
    ValVec3 roll;
    roll.Set(0.0f, 0.0f, s->v18);
    Mat3 r;
    Mat3FromEuler(&r, (const Vec3*)&roll);
    Mat3Mul((Mat3*)&w->mtx, &r, (Mat3*)&w->mtx);
    ValVec3 steer;
    steer.Set(0.0f, s->steer + (left ? 0.0f : 3.1415927f), 0.0f);
    Mat3 r2;
    Mat3FromEuler(&r2, (const Vec3*)&steer);
    Mat3Mul((Mat3*)&w->mtx, &r2, (Mat3*)&w->mtx);
    if (!((f32)__fabs(scale - 1.0f) <= __float_epsilon[0])) {
        w->mtx.basis[0].x *= scale;
        w->mtx.basis[0].y *= scale;
        w->mtx.basis[0].z *= scale;
        w->mtx.basis[1].x *= scale;
        w->mtx.basis[1].y *= scale;
        w->mtx.basis[1].z *= scale;
        w->mtx.basis[2].x *= scale;
        w->mtx.basis[2].y *= scale;
        w->mtx.basis[2].z *= scale;
    }
}

void fn_801F131C(WheelMod* w, f32 unused, int lod0) {
    if (w->state != 3) {
        RotateWheelForSpin(w, lod0 ? 0 : GetWheelLODFromDistance(w, &w->mtx.origin), w->spin);
    }
}

void UpdateWheelSpin(WheelMod* w, f32 unused) {
    if (w->state != 3) {
        RotateWheelForSpin(w, 0, w->spin);
    }
}

void DrawWheelModel(WheelMod* w, const ValMatrix* m) {
    DrawModelMasked(w->cls->lods[0].slow[w->side], m, 0, CreateModelMaskFromState(0));
}

void DrawWheelShadowLod(WheelMod* w, f32 d2, f32 height) {
    WheelShadow* s = &w->cls->shadow;
    if (d2 > s->offDist2 || w->state == 3) {
        return;
    }
    int i;
    for (i = s->count - 1; i >= 0 && d2 < s->lods[i].dist; i--) {
    }
    if (i < 0) {
        return;
    }
    DrawModelShadowVolume(s->lods[i].model, &w->mtx, -1, s->baseLen + height);
}

void DrawWheelShadow(WheelMod* w, const ValMatrix* m, f32 height) {
    if (w->cls->shadow.count > 0) {
        DrawModelShadowVolume(w->cls->shadow.lods[0].model, m, -1, height);
    }
}


void DrawWheelGroundShadow(WheelMod* w, const ValMatrix* m, s16 hint) {
    WheelShadow* s = &w->cls->shadow;
    f32 zoom = GetViewAspectScale(-1);
    zoom = zoom * zoom;
    f32 d2 = Mul(GetSquaredDistanceToCamera(&w->mtx.origin), zoom);
    int i;
    for (i = s->count - 1; i >= 0 && d2 < s->lods[i].dist; i--) {
    }
    if (d2 < s->offDist2 && i >= 0) {
        ValVec3 p = m->origin;
        if (SnapToGroundKeepHint(&hint, &p) && m->origin.y > p.y) {
            DrawModelShadowVolume(s->lods[i].model, m, -1, s->baseLen + m->origin.y - p.y);
        }
    }
}

f32 GetTireRadius(WheelMod* w) { return w->cls->tireRadius; }

int GetWheelLODFromDistance(WheelMod* w, const ValVec3* pos) {
    f32 zoom = GetViewAspectScale(-1);
    zoom = zoom * zoom;
    f32 d2 = Mul(GetSquaredDistanceToCamera(pos), zoom);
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
        ValVec3 a;
        a.x = spin * (left ? 1.0f : -1.0f);
        a.y = 0.0f;
        a.z = 0.0f;
        Mat3 r;
        Mat3FromEuler(&r, (const Vec3*)&a);
        Mat3Mul((Mat3*)&m, &r, (Mat3*)&m);
    }
    f32 k = w->cls->scale;
    m.basis[0].x *= k;
    m.basis[0].y *= k;
    m.basis[0].z *= k;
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
            fn_802E317C("wheelmod: not all wheels deallocated!");
        }
    }
}

WheelMod* GetWheelMod(s32 car, s32 index) { return gWheelMods[GetWheelSlotIndex(car, index)]; }

void CheckWheelEntryDuplicate(WheelMod* w) {
    s32 i = GetWheelSlotIndex(w->car, w->index);
    if (gWheelMods[i]) {
        fn_802E317C("wheelmod: duplicate wheel entry: car %d, wheel %d", w->car, w->index);
    }
    gWheelMods[i] = w;
}

void ValidateWheelEntry(WheelMod* w) {
    s32 i = GetWheelSlotIndex(w->car, w->index);
    if (!gWheelMods[i]) {
        fn_802E317C("wheelmod: could not find wheel entry: car %d, wheel %d", w->car, w->index);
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
        fn_802E317C("wheelmod: can't create model mask (invalid state %x)", state & ~0x10);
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
    virtual void vf1C(void);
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
    virtual void vf1C(void);
    virtual void Set(const AnimSlot* s);
    WheelSlot slot;  // offset 0x3C
    WheelMod* wheel;    // offset 0x80
};

WheelAnim::WheelAnim(const char* name) {
    Bind(name);
    memset(&slot, 0, sizeof(WheelSlot));
    wheel = 0;
    fn_80297988(this);
}

WheelAnim::~WheelAnim(void) {}

void WheelAnim::Draw(void) {
    if (wheel) {
        DrawWheelModel(wheel, &frame);
    }
}

void WheelAnim::vf1C(void) {
    if (wheel) {
        DrawWheelGroundShadow(wheel, &frame, Flags());
    }
}

void WheelAnim::Set(const AnimSlot* s) {
    AnimObj::Set(s);
    slot = *(const WheelSlot*)s;
    if (slot.attached) {
        wheel = GetWheelMod(slot.car, slot.index);
    } else {
        wheel = 0;
    }
}
