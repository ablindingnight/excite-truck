// Particle manager (0x8028DF58-0x80291784): particle systems built from .val tables ("Max_particles",
// "Spew_rate", colour/size/alpha ramps...), shared by name with a reference count, kept in a ring buffer
// of particles per system, sorted by priority bucket and texture for drawing, and drawn as camera-facing
// quads in batches of eight (plain, animated flipbook, and rotating/shaded variants). Names are guesses
// apart from the strings.
#include "game/common.h"
#include "game/partparams.h"
#include <revolution/MTX/vec.h>
#include <string.h>
#include "game/mathutil.h"

extern "C" {
void GamePanic(const char* fmt, ...);  // fatal
void DebugPrint(const char* fmt, ...);  // warning print
int strcasecmp(const char* a, const char* b);
int strncasecmp(const char* a, const char* b, size_t n);
double fmod(double x, double y);
ValueNode* FindTrackEffectNode(const char* name);
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);  // random float
f32 EfxRandomFloat(f32 lo, f32 hi);            // random float
int EfxRandomMod(int n);                     // random int
f32 GetWorldTime(void);                      // game time
s32 LoadTextureByName(const char* name, int flags);  // load texture
void gxForgetTexture(s32 tex);
void BeginTexturedDrawWorld(s32 tex);
void EndTexturedDraw(void);
f32 fn_802C9A4C(f32 x);
void fn_802C8DB8(void* verts, int nverts, const u16* idx, int n);
}

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);
void operator delete(void* p);

extern f32 __float_epsilon[];  // FLT_EPSILON

typedef ValVec3 V3;

// Camera: common.h's PlainValMatrix.
extern "C" PlainValMatrix* GetCameraMatrix(void);

struct Particle {
    Particle(void);
    V3 pos;      // offset 0x0
    V3 vel;      // offset 0xC
    f32 birth;   // offset 0x18
    u8 rot;      // offset 0x1C
    u8 frame;    // offset 0x1D
    u8 spin;     // offset 0x1E
    f32 angVel;  // offset 0x20
    f32 size;    // offset 0x24
};

struct PVtx {
    V3 pos;     // offset 0x0
    u32 color;  // offset 0xC
    f32 u, v;   // offset 0x10
};

struct QuadBatch {
    QuadBatch(void) {
        for (int i = 0; i < 8; i++) {
            idx[i * 6 + 0] = i * 4;
            idx[i * 6 + 1] = i * 4 + 1;
            idx[i * 6 + 2] = i * 4 + 2;
            idx[i * 6 + 3] = i * 4;
            idx[i * 6 + 4] = i * 4 + 2;
            idx[i * 6 + 5] = i * 4 + 3;
        }
        n = 0;
    }
    void Add(const PVtx* q) {
        if (n >= 8) {
            fn_802C8DB8(v, n * 4, idx, n * 6);
            n = 0;
        }
        for (int i = 0; i < 4; i++) {
            v[n * 4 + i] = q[i];
        }
        n++;
    }
    void Flush(void) {
        if (n > 0) {
            fn_802C8DB8(v, n * 4, idx, n * 6);
            n = 0;
        }
    }
    PVtx v[32];   // offset 0x0
    u16 idx[48];  // offset 0x300
    s32 n;        // offset 0x360
};

struct PartSys : PartParams {
    PartSys(const PartParams* p, const char* tex);
    ~PartSys(void);
    void SetParams(const PartParams* p);
    void Reset(void);
    void Update(f32 t);
    void Draw(void);
    void Add(const V3* pos, const V3* vel, f32 angVel, f32 size);
    void Integrate(V3* out, const Particle* p, f32 age);
    void DrawSprites(Particle* p, int n);
    void DrawAnimated(Particle* p, int n);
    f32 CellOf(int n) { return (f32)n * cell; }
    void DrawRotating(Particle* p, int n);
    int CanEmit(void) { return accum >= 1.0f - __float_epsilon[0] && head != tail; }
    Particle* parts;  // offset 0x8C
    s32 head;         // offset 0x90
    s32 tail;         // offset 0x94
    s32 cap;          // offset 0x98
    f32 accum;        // offset 0x9C
    f32 invLife;      // offset 0xA0
    s32 tex;          // offset 0xA4
    s32 grid;         // offset 0xA8
    f32 cell;         // offset 0xAC
};

struct SysList {
    SysList(void) { count = 0; }
    PartSys* items[64];  // offset 0x0
    s32 count;        // offset 0x100
};

struct TypeEntry {
    char name[16];  // offset 0x0
    PartSys* sys;      // offset 0x10
    s32 refs;       // offset 0x14
};

// PartTweak's base, the editing interface (names unproven). Every slot is pure, so its table (emitted here because
// CreateEditInterface constructs a PartTweak) is retail's all-zero block after the vtables (lbl_8034911C). vf18/vf1C
// still have bodies: the empty out-of-line functions that PartTweak's overrides tail-call (retail fn_802916E8/EC).
struct TweakBase {
    virtual ~TweakBase(void) = 0;
    virtual s32 vf0C(void) = 0;
    virtual s32 vf10(void) = 0;
    virtual int vf14(void) = 0;
    virtual void vf18(void) = 0;
    virtual void vf1C(void) = 0;
    virtual void Enable(void) = 0;
};
inline TweakBase::~TweakBase(void) {}

struct PartTweak2 {
    virtual ~PartTweak2(void);
};

struct TypeTable {
    TypeTable(void) { count = 0; }
    TypeEntry e[64];  // offset 0x0
    s32 count;        // offset 0x600
    virtual void Add(PartSys* s, const char* name);
    virtual int Release(PartSys* s);
};

typedef void (PartSys::*DrawFn)(Particle*, int);

ModuleTag lbl_8055F730;
f32 gParticleTime;  // particle clock
u8 allow_particle_add;   // between pre- and post-update
u8 lbl_8055F73D;
PartSys* gFirstPartSys;  // first system in draw order
u8 gPartSysNeedsSort;     // needs sorting
s32 lbl_8055F748;
u8 lbl_8055F74C;  // warned about adds outside the update

SysList gPartSysList;    // every system, in draw order
SysList gParamPartSysList;    // systems made from explicit params
TypeTable gPartTypes;  // systems shared by table name
// A buffer whose user was stripped (type unproven); the linker keeps it because this unit addresses its .bss from
// the section start.
u8 lbl_804B3CC0[0x200];

extern "C" {

void ClearPartSysList(SysList* l);
void ClearSysList(SysList* l);
void AddToPartSysList(SysList* l, PartSys* s);
int RemoveParticleSystem(SysList* l, PartSys* s);
void ResetTypeTableCount(TypeTable* t);
void ClearTypeTable(TypeTable* t);
int FindPartTypeByName(TypeTable* t, const char* name, s32* idx);
void SortPartSysByPriority(SysList* l);
void fn_8028F5A0(const void* owner, PartSys* s);
void fn_8028F5A4(void);
void EmitSizedParticle(PartSys* s, const V3* pos, const V3* dir, f32 size);
void EmitParticleEffect(PartSys* s, const V3* pos, const V3* dir, f32 scale);
void EmitSpinningParticle(PartSys* s, const V3* pos, const V3* dir, f32 angVel);
void LoadParticleParams(PartParams* p, ValueNode* vn);

void ResetParticleGlobals(void) {
    ClearPartSysList(&gPartSysList);
    ClearPartSysList(&gParamPartSysList);
    ResetTypeTableCount(&gPartTypes);
    gFirstPartSys = 0;
    gPartSysNeedsSort = 1;
    lbl_8055F748 = 0;
}

void SortParticleSystems(void) {
    if (gPartSysList.count > 0) {
        SortPartSysByPriority(&gPartSysList);
        gFirstPartSys = gPartSysList.items[0];
    }
    gPartSysNeedsSort = 0;
}

void fn_8028DFFC(void) {
    ResetParticleGlobals();
    lbl_8055F73D = 1;
}

void SortPartSystems(void) {
    if (gPartSysList.count > 0) {
        SortPartSysByPriority(&gPartSysList);
        gFirstPartSys = gPartSysList.items[0];
    }
    gPartSysNeedsSort = 0;
}

void SetParticleTimeStep(f32 t) {
    gParticleTime = t;
    allow_particle_add = 1;
}

void UpdateAllItems(void) {
    allow_particle_add = 0;
    for (int i = 0; i < gPartSysList.count; i++) {
        gPartSysList.items[i]->Update(gParticleTime);
    }
}

void InitParticleManager(void) {
    fn_8028F5A4();
    ClearTypeTable(&gPartTypes);
    ClearSysList(&gParamPartSysList);
    ClearSysList(&gPartSysList);
}

void ResetAllItems(void) {
    gParticleTime = 0.0f;
    for (int i = 0; i < gPartSysList.count; i++) {
        gPartSysList.items[i]->Reset();
    }
}

void ResetParticleTime(void) {
    gParticleTime = GetWorldTime();
    allow_particle_add = 1;
}

void UpdateParticleSystems(void) {
    allow_particle_add = 0;
    for (int i = 0; i < gPartSysList.count; i++) {
        gPartSysList.items[i]->Update(gParticleTime);
    }
}

static inline s32 TexOf(const PartSys* p) { return p->tex; } // name unproven

void DrawParticleSystems(int) {
    if (gFirstPartSys) {
        f32 old = fn_802C9A4C(0.0f);
        s32 tex = gFirstPartSys->tex;
        BeginTexturedDrawWorld(tex);
        for (int i = 0; i < gPartSysList.count; i++) {
            s32 t = TexOf(gPartSysList.items[i]);
            if (t != tex) {
                EndTexturedDraw();
                BeginTexturedDrawWorld(t);
                tex = t;
            }
            gPartSysList.items[i]->Draw();
        }
        EndTexturedDraw();
        fn_802C9A4C(old);
    }
}

static const char* gParticleTypeNames[3] = {"Simple", "Animated", "Rotating"};

PartSys* CreateParticleSystem(const PartParams* p, const void* owner, const char* tex) {
    PartSys* s = new ("partman") PartSys(p, tex);
    AddToPartSysList(&gParamPartSysList, s);
    AddToPartSysList(&gPartSysList, s);
    fn_8028F5A0(owner, s);
    return s;
}

void DestroyParticleSystem(PartSys* s) {
    if (RemoveParticleSystem(&gParamPartSysList, s)) {
        RemoveParticleSystem(&gPartSysList, s);
        delete s;
    }
}

PartSys* LoadParticleSystem(const char* name) {
    s32 idx = -1;
    if (FindPartTypeByName(&gPartTypes, name, &idx)) {
        TypeEntry* e = &gPartTypes.e[idx];
        e->refs++;
        return e->sys;
    }
    PartParams p;
    ValueNode* vn = FindTrackEffectNode(name);
    if (!vn) {
        GamePanic("particle: could not find table %s", name);
    }
    LoadParticleParams(&p, vn);
    PartSys* s = new ("partman") PartSys(&p, vn->GetValue("texture"));
    gPartTypes.Add(s, name);
    AddToPartSysList(&gPartSysList, s);
    fn_8028F5A0(name, s);
    return s;
}

void ProcessPartSystemRelease(PartSys* s) {
    if (gPartTypes.Release(s)) {
        RemoveParticleSystem(&gPartSysList, s);
        delete s;
    }
}

void EmitParticles(PartSys* s, const V3* pos, const V3* dir) { EmitParticleEffect(s, pos, dir, 1.0f); }

void EmitDustTrail(PartSys* s, const V3* pos, const V3* dir, f32 size) { EmitSizedParticle(s, pos, dir, size); }

void EmitParticleTrail(PartSys* s, const V3* pos, const V3* dir, f32 angVel) { EmitSpinningParticle(s, pos, dir, angVel); }


int FindParticleTypeIndex(const char* name) {
    for (int i = 0; i < 3; i++) {
        if (strcasecmp(name, gParticleTypeNames[i]) == 0) {
            return i;
        }
    }
    GamePanic("particle: could not find type '%s'", name);
    return 3;
}

}  // extern "C"

PartParams::PartParams(void) { memset(this, 0, sizeof(PartParams)); }

extern "C" {

struct V3c : V3 {
    V3c(f32 a, f32 b, f32 c) {
        x = a;
        y = b;
        z = c;
    }
};

void LoadParticleParams(PartParams* p, ValueNode* vn) {
    memset(p, 0, sizeof(PartParams));
    p->type = FindParticleTypeIndex(vn->GetValue("Type"));
    p->maxParticles = vn->GetIntValue("Max_particles");
    p->maxLife = vn->GetFloat("Max_life");
    p->spewRate = vn->GetFloat("Spew_rate");
    f32 xz = vn->GetFloat("Random_spread_(xz)", 0.0f);
    f32 y = vn->GetFloat("Random_spread_(y)", 0.0f);
    p->spread = V3c(xz, y, xz);
    xz = vn->GetFloat("Velocity_scale_(xz)", 0.0f);
    y = vn->GetFloat("Velocity_scale_(y)", 0.0f);
    p->velScale = V3c(xz, y, xz);
    p->upKick = vn->GetFloat("Upwards_kick", 0.0f);
    p->angSpread = vn->GetFloat("Angular_spread", 0.0f);
    p->priority = vn->GetInt("Priority", 5);
    p->shading = vn->GetFloat("Shading", 0.0f);
    p->gravity = vn->GetFloat("Gravity", 0.0f);
    p->drag = vn->GetFloat("Drag", 0.0f);
    p->randomRot = vn->GetBool("Random_init_rot", 1);
    p->sizeAccel = vn->GetFloat("Size_acceleration", 0.0f);
    p->sizeRamp = vn->GetFloat("Size_ramp", 0.0f);
    p->sizeConst = vn->GetFloat("Size_constant", 0.0f);
    p->alphaRamp = vn->GetFloat("Alpha_ramp", 0.0f);
    p->alphaConst = vn->GetFloat("Alpha_constant", 0.0f);
    p->angRamp = vn->GetFloat("Angular_ramp", 0.0f);
    p->angConst = vn->GetFloat("Angular_constant", 0.0f);
    p->farDist = vn->GetFloat("Far_distance", 1.0f);
    p->nearAlpha = vn->GetFloat("Near_alpha", 0.0f);
    if (vn->Has("Bright_ramp") || vn->Has("Bright_constant")) {
        p->redRamp = p->greenRamp = p->blueRamp = vn->GetFloat("Bright_ramp", 0.0f);
        p->redConst = p->greenConst = p->blueConst = vn->GetFloat("Bright_constant", 0.0f);
    } else if (vn->Has("Start_color") || vn->Has("End_color")) {
        ValVec3 start = vn->GetVec3Or("Start_color", V3c(0.0f, 0.0f, 0.0f));
        ValVec3 end = vn->GetVec3Or("End_color", V3c(0.0f, 0.0f, 0.0f));
        p->redRamp = end.x - start.x;
        p->redConst = start.x;
        p->greenRamp = end.y - start.y;
        p->greenConst = start.y;
        p->blueRamp = end.z - start.z;
        p->blueConst = start.z;
    } else {
        p->redRamp = vn->GetFloat("Red_ramp", 0.0f);
        p->redConst = vn->GetFloat("Red_constant", 0.0f);
        p->greenRamp = vn->GetFloat("Green_ramp", 0.0f);
        p->greenConst = vn->GetFloat("Green_constant", 0.0f);
        p->blueRamp = vn->GetFloat("Blue_ramp", 0.0f);
        p->blueConst = vn->GetFloat("Blue_constant", 0.0f);
    }
    if (vn->Has("tint_override")) {
        ValVec3 tint = vn->GetVec3Or("tint_override", V3c(0.0f, 0.0f, 0.0f));
        p->redRamp = 0.0f;
        p->redConst = tint.x;
        p->greenRamp = 0.0f;
        p->greenConst = tint.y;
        p->blueRamp = 0.0f;
        p->blueConst = tint.z;
    }
    p->animRamp = vn->GetFloat("Animation_ramp", 0.0f);
    p->frames = vn->GetInt("#Frames", 1);
    p->randomFrame = vn->GetBool("Random_initial_frame", 0);
}

void ClearPartSysList(SysList* l) { l->count = 0; }

void ClearSysList(SysList* l) { l->count = 0; }

void AddToPartSysList(SysList* l, PartSys* s) {
    l->items[l->count] = s;
    l->count++;
}

int RemoveParticleSystem(SysList* l, PartSys* s) {
    for (int i = 0; i < l->count; i++) {
        if (l->items[i] == s) {
            l->items[i] = 0;
            return 1;
        }
    }
    GamePanic("particle: could not find system %x in bucket", s);
    return 0;
}

void ResetTypeTableCount(TypeTable* t) { t->count = 0; }

void ClearTypeTable(TypeTable* t) { t->count = 0; }

int FindPartTypeByName(TypeTable* t, const char* name, s32* idx) {
    for (int i = 0; i < t->count; i++) {
        if (strncasecmp(name, t->e[i].name, 15) == 0) {
            *idx = i;
            return 1;
        }
    }
    return 0;
}

}  // extern "C"

void TypeTable::Add(PartSys* s, const char* name) {
    strncpy(e[count].name, name, 16);
    e[count].name[15] = 0;
    e[count].sys = s;
    e[count].refs = 1;
    count++;
}

int TypeTable::Release(PartSys* s) {
    for (int i = 0; i < count; i++) {
        if (e[i].sys == s) {
            return --e[i].refs == 0;
        }
    }
    GamePanic("particle: could not find system %x in bucket", s);
    return 0;
}

// The type table dump (dead in the shipped build; only its strings remain).
static void DumpTypeTable(const char* name, const TypeTable* t) {
    DebugPrint("%s: %d systems", name, t->count);
    for (int i = 0; i < t->count; i++) {
        DebugPrint("\t%2d: %d, %d", i, t->e[i].refs, t->e[i].sys);
    }
}

extern "C" {

void BucketPartSystems(SysList* buckets, SysList* l) {
    for (int i = 0; i < l->count; i++) {
        AddToPartSysList(&buckets[l->items[i]->priority - 1], l->items[i]);
    }
}

s32 FindSharedParticleTexture(SysList* a, SysList* b, s32 tex) {
    int n;
    int found;
    int j;
    int i;
    s32 t;
    PartSys **q;
    for (i = 0; i < a->count; i++) {
        t = a->items[i]->tex;
        if (t != tex) {
            found = 0;
            j = 0;
            n = b->count;
            q = b->items;
            while (!found && j < n) {
                found = t == (*q)->tex;
                q++;
                j++;
            }
            if (found) {
                return t;
            }
        }
    }
    return -2;
}

s32 FindNextBucketTexture(SysList* buckets, int i, s32 tex) {
    for (int k = i + 1; k < 9; k++) {
        if (buckets[k].count > 0) {
            return FindSharedParticleTexture(&buckets[i], &buckets[k], tex);
        }
    }
    return -2;
}

static inline bool ContainsTexture(PartSys* const* items, int n, s32 tex) {
    bool found = false;
    for (int k = 0; !found && k < n; ++k) {
        found = items[k]->tex == tex;
    }
    return found;
}

static inline void AppendTexturePeers(SysList* l, int k, PartSys** m, int& nMid, s32 t) {
    for (; k < l->count; ++k) {
        PartSys* peer = l->items[k];
        if (peer->tex == t) {
            *m++ = peer;
            nMid++;
        }
    }
}

void SortPartSysByTexture(SysList* l, s32 first, s32 last) {
    s32 t;
    PartSys** o;
    PartSys* p;
    PartSys* out[64];
    int nFirst = 0;
    int nMid = 0;
    int nLast = 0;
    memset(out, 0, sizeof(out));
    int i;
    if (first != -2) {
        o = out;
        for (i = 0; i < l->count; i++) {
            p = l->items[i];
            if (p->tex == first) {
                *o++ = p;
                nFirst++;
            }
        }
    }
    if (last != -2) {
        for (int j = 0; j < l->count; j++) {
            const s32 tex = l->items[j]->tex;
            if (tex == last) {
                out[l->count - nLast - 1] = l->items[j];
                nLast++;
            }
        }
    }
    PartSys* s;
    for (int j = 0; j < l->count; j++) {
        s = l->items[j];
        t = TexOf(s);
        if (t != first && t != last) {
            bool found = ContainsTexture(out + nFirst, nMid, t);
            if (!found) {
                PartSys* peer;
                out[nFirst + nMid] = s;
                nMid++;
                for (int k = j + 1; k < l->count; ++k) {
                    peer = l->items[k];
                    if (peer->tex == t) {
                        out[nFirst + nMid] = peer;
                        nMid++;
                    }
                }
            }
        }
    }
    memcpy(l->items, out, l->count * sizeof(PartSys*));
}

void SortPartSysByPriority(SysList* all) {
    SysList buckets[9];
    BucketPartSystems(buckets, all);
    SysList* b = buckets;
    s32 prev = -2;
    int off = 0;
    for (int i = 0; i < 9; i++) {
        s32 next = FindNextBucketTexture(buckets, i, prev);
        SortPartSysByTexture(b, prev, next);
        memcpy(&all->items[off], b->items, b->count * sizeof(PartSys*));
        off += b->count;
        prev = next;
        b++;
    }
}

void CalcParticleVelocity(V3* out, const V3* dir, const V3* spread, const V3* scale, f32 kick, f32 k) {
    out->x = dir->x * scale->x + k * GetRandomFloatInRange(0, -spread->x, spread->x);
    out->y = dir->y * scale->y + k * GetRandomFloatInRange(0, -spread->y, spread->y);
    out->z = dir->z * scale->z + k * GetRandomFloatInRange(0, -spread->z, spread->z);
    out->y += k * kick;
}

int PowerOf4Sqrt(int n) {
    for (int i = 0; i < 4; i++) {
        if (n == 1 << (i * 2)) {
            return 1 << i;
        }
    }
    GamePanic("particle: power_of_4_sqrt failed on %d", n);
    return 0;
}

void fn_8028F5A0(const void* owner, PartSys* s) {}

void fn_8028F5A4(void) {}

}  // extern "C"

struct PartTweak : TweakBase {
    virtual ~PartTweak(void);
    virtual s32 vf0C(void);
    virtual s32 vf10(void);
    virtual int vf14(void);
    virtual void vf18(void);
    virtual void vf1C(void);
    virtual void Enable(void);
    virtual void Disable(void);
    virtual u8 IsEnabled(void);

    s32 f4;               // offset 0x4
    u8 pad8[0x118 - 0x8];
    s32 f118;             // offset 0x118
    u8 on;                // offset 0x11C: set by Enable, cleared by Disable
};

extern "C" void fn_802916E4(PartTweak* t);

PartTweak::~PartTweak(void) { fn_802916E4(this); }

static inline f32 Wave(f32 a) {
    f32 x = (f32)fmod(a, 6.2831855f) - 3.1415927f;
    if (!(*(u32*)&x & 0x80000000)) {
        f32 t = 2.0f * x / 3.1415927f - 1.0f;
        return 1.0f - t * t;
    }
    f32 y = -x;
    f32 t = 2.0f * y / 3.1415927f - 1.0f;
    return -(1.0f - t * t);
}

extern "C" void RotateParticleAxes(V3* a, V3* b, f32 angle, const PlainValMatrix* m) {
    f32 s = Wave(angle);
    f32 c = Wave(1.5707964f + angle);
    a->x = c * m->basis.x.x + s * m->basis.y.x;
    a->y = c * m->basis.x.y + s * m->basis.y.y;
    a->z = c * m->basis.x.z + s * m->basis.y.z;
    b->x = c * m->basis.y.x - s * m->basis.x.x;
    b->y = c * m->basis.y.y - s * m->basis.x.y;
    b->z = c * m->basis.y.z - s * m->basis.x.z;
}

PartSys::PartSys(const PartParams* p, const char* tex) {
    SetParams(p);
    parts = new ("particles") Particle[p->maxParticles];
    cap = p->maxParticles;
    this->tex = LoadTextureByName(tex, 0);
}

inline Particle::Particle(void) {}

PartSys::~PartSys(void) {
    gxForgetTexture(tex);
    delete[] parts;
}

void PartSys::Reset(void) {
    head = -1;
    tail = 0;
    accum = 0.0f;
}

void PartSys::Update(f32 t) {
    if (accum >= 1.0f - __float_epsilon[0]) {
        accum -= 1.0f;
    }
    int i = head;
    accum += spewRate;
    if (i < 0) {
        return;
    }
    f32 cutoff = t - maxLife;
    if (i < tail) {
        while (i < tail && parts[i].birth < cutoff) {
            i++;
        }
        if (i != tail) {
            head = i;
            return;
        }
        head = -1;
        tail = 0;
        return;
    }
    while (i < cap && parts[i].birth < cutoff) {
        i++;
    }
    if (i == cap) {
        int j = 0;
        while (j < tail && parts[j].birth < cutoff) {
            j++;
        }
        if (j != tail) {
            head = j;
            return;
        }
        head = -1;
        tail = 0;
        return;
    }
    head = i;
}

static DrawFn gPartDrawFns[3] = {&PartSys::DrawSprites, &PartSys::DrawAnimated, &PartSys::DrawRotating};

void PartSys::Draw(void) {
    if (head < 0) {
        return;
    }
    if (head < tail) {
        (this->*gPartDrawFns[type])(parts + head, tail - head);
    } else {
        (this->*gPartDrawFns[type])(parts + head, cap - head);
        (this->*gPartDrawFns[type])(parts, tail);
    }
}

extern "C" {

void EmitSizedParticle(PartSys* s, const V3* pos, const V3* dir, f32 size) {
    if (s->CanEmit()) {
        V3 v;
        CalcParticleVelocity(&v, dir, &s->spread, &s->velScale, s->upKick, 1.0f);
        s->Add(pos, &v, 0.0f, size);
    }
}

void EmitParticleEffect(PartSys* s, const V3* pos, const V3* dir, f32 scale) {
    if (s->CanEmit()) {
        V3 v;
        CalcParticleVelocity(&v, dir, &s->spread, &s->velScale, s->upKick, scale);
        s->Add(pos, &v, 0.0f, 1.0f);
    }
}

void EmitSpinningParticle(PartSys* s, const V3* pos, const V3* dir, f32 angVel) {
    if (s->CanEmit()) {
        V3 v;
        CalcParticleVelocity(&v, dir, &s->spread, &s->velScale, s->upKick, 1.0f);
        s->Add(pos, &v, angVel + EfxRandomFloat(-s->angSpread, s->angSpread), 1.0f);
    }
}

}  // extern "C"

static inline f32 Clamp01(f32 x) {
    x = 1.0f < x ? 1.0f : x;
    return x > 0.0f ? x : 0.0f;
}

void PartSys::SetParams(const PartParams* p) {
    *(PartParams*)this = *p;
    invLife = 1.0f / p->maxLife;
    switch (p->type) {
    case 1:
        grid = PowerOf4Sqrt(frames);
        cell = 1.0f / (f32)grid;
        break;
    }
    drag = Clamp01(drag);
    Reset();
}

// The particle count check on reload (dead in the shipped build; only its string remains).
static void CheckMaxParticles(s32 have, s32 want) {
    if (have != want) {
        DebugPrint("particle: max_particles mismatch!  ignoring...");
    }
}

void PartSys::Add(const V3* pos, const V3* vel, f32 angVel, f32 size) {
    if (!allow_particle_add && !lbl_8055F74C) {
        lbl_8055F74C = 1;
        DebugPrint("%s", "particle: added particle outside of ParticlePreUpdate() and ParticlePostUpdate()");
    }
    Particle p;
    p.pos = *pos;
    p.vel = *vel;
    p.birth = gParticleTime;
    p.size = size;
    switch (type) {
    case 0:
        p.rot = randomRot ? EfxRandomMod(4) : 0;
        break;
    case 1:
        p.frame = randomFrame ? EfxRandomMod(frames) : 0;
        break;
    case 2:
        p.spin = randomRot ? EfxRandomMod(0xFF) : 0;
        p.angVel = angVel;
        break;
    default:
        GamePanic("particle: invalid type %d", type);
        break;
    }
    if (head < 0) {
        parts[0] = p;
        head = 0;
        tail = 1;
    } else {
        parts[tail] = p;
        tail = (tail + 1) % cap;
    }
}

// The particle editor hook (name and parameter unproven). Nothing calls it in the shipped build, so the linker strips
// it; what remains is its warning string and TweakBase's table, which the inline PartTweak constructor makes this
// file emit. Every TweakBase slot is pure, so that table is retail's all-zero block (waterpool's IWaterIface and
// WaterCreateEditIface are the same pattern). Without the construction no table is emitted and the linked main.dol
// is 0x20 bytes short (chalpath-link lane, 2026-12-02; dossier unitlink_partman_2026-12-01).
TweakBase* CreateEditInterface(int editMode) {
    if (!editMode) {
        DebugPrint("particle: tried to create editing interface in non-edit mode");
        return 0;
    }
    return new ("partman") PartTweak;
}

void PartSys::Integrate(V3* out, const Particle* p, f32 age) {
    f32 damp;
    f32 a;
    a = age * invLife;
    damp = 1.0f + (a * 0.33f - 1.0f) * (drag * a);
    f32 fall;
    V3 v;
    fall = 0.5f * age * (1.0f + (1.5f * drag * a) * (a * 0.33f - 8.0f / 9.0f));
    v.x = p->vel.x * damp;
    v.y = p->vel.y * damp;
    v.z = p->vel.z * damp;
    v.y -= 9.81f * gravity * fall;
    out->x = p->pos.x + v.x * age;
    out->y = p->pos.y + v.y * age;
    out->z = p->pos.z + v.z * age;
}


static inline u8 Byte(f32 x) {
    int v = (int)x;
    v = v > 0 ? v : 0;
    return v < 0xFF ? v : 0xFF;
}


/* Helper name unproven */
static inline void SetSpriteCorner(V3& out, f32 scale, const V3& d, const V3& p) {
    out.x = p.x + d.x * scale;
    out.y = p.y + d.y * scale;
    out.z = p.z + d.z * scale;
}

void PartSys::DrawSprites(Particle* p, int n) {
    f32 t0;
    PlainValMatrix* cam;
    f32 age;
    PlainValMatrix m;
    f32 size;
    cam = GetCameraMatrix();
    int i;
    t0 = gParticleTime;
    V3 d1;
    V3 d2;
    d1.x = cam->basis.y.x - cam->basis.x.x;
    d1.y = cam->basis.y.y - cam->basis.x.y;
    d1.z = cam->basis.y.z - cam->basis.x.z;
    d2.x = cam->basis.y.x + cam->basis.x.x;
    d2.y = cam->basis.y.y + cam->basis.x.y;
    d2.z = cam->basis.y.z + cam->basis.x.z;
    QuadBatch batch;
    for (i = 0; i < n; p++, i++) {
        f32 t;
        u8 a;
        age = t0 - p->birth;
        u8 g;
        t = age * invLife;
        size = 0.5f * (sizeConst + sizeRamp * age + 0.5f * sizeAccel * Sq(age));
        V3 pos;
        Integrate(&pos, p, age);
        f32 fade;
        u8 b;
        m = *GetCameraMatrix();
        V3 d;
        u32 color;
        d.x = m.origin.x - pos.x;
        d.y = m.origin.y - pos.y;
        d.z = m.origin.z - pos.z;
        f32 ratio = PSVECDotProduct((const Vec*)&d, (const Vec*)&d) / (1.0f + farDist * farDist);
        fade = Clamp01(nearAlpha + ratio * (1.0f - nearAlpha));
        b = Byte(255.0f * (blueConst + blueRamp * t));
        g = Byte(255.0f * (greenConst + greenRamp * t));
        const u32 r = Byte(255.0f * (redConst + redRamp * t));
        a = Byte(p->size * (fade * (255.0f * (alphaConst + alphaRamp * t))));
        color = ARGB(a, r, g, b);
        int rot = p->rot;
        const struct { int v, u; } uv = {(rot >> 1) & 1, ((rot + 1) & 2) >> 1};
        PVtx q[4];
        SetSpriteCorner(q[0].pos, size, d1, pos);
        SetSpriteCorner(q[1].pos, size, d2, pos);
        SetSpriteCorner(q[2].pos, -size, d1, pos);
        SetSpriteCorner(q[3].pos, -size, d2, pos);
        q[0].color = q[1].color = q[2].color = q[3].color = color;
        q[0].u = q[1].v = uv.u;
        q[0].v = q[3].u = uv.v;
        q[1].u = q[2].v = 1 - uv.v;
        q[2].u = q[3].v = 1 - uv.u;
        batch.Add(q);
    }
    batch.Flush();
}

void PartSys::DrawAnimated(Particle* p, int n) {
    PlainValMatrix* cam = GetCameraMatrix();
    f32 t0 = gParticleTime;
    V3 d1;
    V3 d2;
    d1.x = cam->basis.y.x - cam->basis.x.x;
    d1.y = cam->basis.y.y - cam->basis.x.y;
    d1.z = cam->basis.y.z - cam->basis.x.z;
    d2.x = cam->basis.y.x + cam->basis.x.x;
    d2.y = cam->basis.y.y + cam->basis.x.y;
    d2.z = cam->basis.y.z + cam->basis.x.z;
    QuadBatch batch;
    for (int i = 0; i < n; p++, i++) {
        f32 age = t0 - p->birth;
        f32 t = age * invLife;
        f32 size = 0.5f * (sizeConst + sizeRamp * age + 0.5f * sizeAccel * Sq(age));
        int frame = (p->frame + (int)(t * ((f32)frames * animRamp))) % frames;
        V3 pos;
        Integrate(&pos, p, age);
        PlainValMatrix m = *GetCameraMatrix();
        V3 d;
        d.x = m.origin.x - pos.x;
        d.y = m.origin.y - pos.y;
        d.z = m.origin.z - pos.z;
        f32 ratio = PSVECDotProduct((const Vec*)&d, (const Vec*)&d) / (1.0f + farDist * farDist);
        f32 fade = Clamp01(nearAlpha + ratio * (1.0f - nearAlpha));
        u8 b = Byte(255.0f * (blueConst + blueRamp * t));
        u8 g = Byte(255.0f * (greenConst + greenRamp * t));
        u8 r = Byte(255.0f * (redConst + redRamp * t));
        u8 a = Byte(p->size * (fade * (255.0f * (alphaConst + alphaRamp * t))));
        u32 color = ARGB(a, r, g, b);
        PVtx q[4];
        q[0].pos.x = pos.x + d1.x * size;
        q[0].pos.y = pos.y + d1.y * size;
        q[0].pos.z = pos.z + d1.z * size;
        q[1].pos.x = pos.x + d2.x * size;
        q[1].pos.y = pos.y + d2.y * size;
        q[1].pos.z = pos.z + d2.z * size;
        q[2].pos.x = pos.x + d1.x * -size;
        q[2].pos.y = pos.y + d1.y * -size;
        q[2].pos.z = pos.z + d1.z * -size;
        q[3].pos.x = pos.x + d2.x * -size;
        q[3].pos.y = pos.y + d2.y * -size;
        q[3].pos.z = pos.z + d2.z * -size;
        q[0].color = q[1].color = q[2].color = q[3].color = color;
        q[0].u = q[3].u = CellOf(frame % grid);
        q[1].u = q[2].u = CellOf(frame % grid + 1);
        q[0].v = q[1].v = CellOf(frame / grid);
        q[2].v = q[3].v = CellOf(frame / grid + 1);
        batch.Add(q);
    }
    batch.Flush();
}


// Name unproven.
static inline f32 ParticleLightFraction(f32 y, const f32& originY, f32 inv, f32 shade) {
    return 1.0f - shade * (1.0f - inv * (y - originY));
}

void PartSys::DrawRotating(Particle* p, int n) {
    f32 size;
    PlainValMatrix* cam = GetCameraMatrix();
    f32 now = gParticleTime;
    f32 shade = 0.5f * shading;
    QuadBatch batch;
    for (int i = 0; i < n; p++, i++) {
        f32 age = now - p->birth;
        f32 t = age * invLife;
        f32 inv;
        size = 0.5f * (sizeConst + sizeRamp * age + 0.5f * sizeAccel * Sq(age));
        size = size > 0.001f ? size : 0.001f;
        inv = 1.0f / (1.414f * size);
        f32 ang = 6.2831855f * (f32)p->spin / 256.0f + p->angVel * age * (angConst + angRamp * t);
        ang = (f32)fmod(ang, 6.2831855f);
        ang = 6.2831855f + ang;
        V3 pos;
        Integrate(&pos, p, age);
        V3 a;
        V3 b;
        RotateParticleAxes(&a, &b, ang, cam);
        PlainValMatrix m = *GetCameraMatrix();
        V3 d;
        d.x = m.origin.x - pos.x;
        d.y = m.origin.y - pos.y;
        d.z = m.origin.z - pos.z;
        f32 ratio = PSVECDotProduct((const Vec*)&d, (const Vec*)&d) / (1.0f + farDist * farDist);
        f32 fade = Clamp01(nearAlpha + ratio * (1.0f - nearAlpha));
        PVtx q[4];
        q[0].pos.x = pos.x + a.x * -size;
        q[0].pos.y = pos.y + a.y * -size;
        q[0].pos.z = pos.z + a.z * -size;
        q[0].pos.x += b.x * size;
        q[0].pos.y += b.y * size;
        q[0].pos.z += b.z * size;
        q[1].pos.x = q[0].pos.x + a.x * (2.0f * size);
        q[1].pos.y = q[0].pos.y + a.y * (2.0f * size);
        q[1].pos.z = q[0].pos.z + a.z * (2.0f * size);
        q[2].pos.x = q[1].pos.x + b.x * (-2.0f * size);
        q[2].pos.y = q[1].pos.y + b.y * (-2.0f * size);
        q[2].pos.z = q[1].pos.z + b.z * (-2.0f * size);
        q[3].pos.x = q[0].pos.x + b.x * (-2.0f * size);
        q[3].pos.y = q[0].pos.y + b.y * (-2.0f * size);
        q[3].pos.z = q[0].pos.z + b.z * (-2.0f * size);
        q[0].u = q[3].u = 0.0f;
        q[1].u = q[2].u = 1.0f;
        q[0].v = q[1].v = 0.0f;
        q[2].v = q[3].v = 1.0f;
        PVtx* v = q;
        for (int k = 0; k < 4; k++, v++) {
            f32 lit = 255.0f * ParticleLightFraction(v->pos.y, pos.y, inv, shade);
            u8 al = MinI(MaxI((int)(p->size * (fade * (255.0f * (alphaConst + alphaRamp * t)))), 0), 0xFF);
            u8 r = Byte(lit * (redConst + redRamp * t));
            u8 g = Byte(lit * (greenConst + greenRamp * t));
            u8 bl = Byte(lit * (blueConst + blueRamp * t));
            v->color = ARGB(al, r, g, bl);
        }
        batch.Add(q);
    }
    batch.Flush();
}

PartTweak2::~PartTweak2(void) {}

int PartTweak::vf14(void) { return 0; }

extern "C" {

void fn_802916E4(PartTweak* t) {}

}  // extern "C"

void TweakBase::vf18(void) {}

void TweakBase::vf1C(void) {}

s32 PartTweak::vf0C(void) { return f4; }

s32 PartTweak::vf10(void) { return f118; }

void PartTweak::vf18(void) { TweakBase::vf18(); }

void PartTweak::vf1C(void) { TweakBase::vf1C(); }

void PartTweak::Enable(void) { on = 1; }

void PartTweak::Disable(void) { on = 0; }

u8 PartTweak::IsEnabled(void) { return on; }
