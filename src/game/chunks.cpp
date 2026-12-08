// Chunk systems (0x802924E8-0x80294970): debris pieces thrown off cars, terrain and wood. Systems
// are created by name from the track effect tables ("type", "model_base", "instance",
// "remap_texture"), shared through a reference-counted bucket, and each keeps a pool of chunks that
// tumble with one of six random spins, fall, bounce once on the ground and sink away. Car chunks are
// tinted with a dimmed copy of each car's colour. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/modelinfo.h"
#include "game/carmodel.h"
#include <revolution/MTX/vec.h>
#include "game/rmtx.h"
#include "game/plainvec.h"
#include "game/strcopy.h"
#include "game/mathutil.h"

void* operator new(size_t size, const char* tag);

extern "C" {
void* memset(void* p, int c, u32 n);
int strcmp(const char* a, const char* b);
int strncasecmp(const char* a, const char* b, u32 n);
double sqrt(double x);
double sin(double x);
double cos(double x);
}



// A random tumble: an axis, a speed and this frame's rotation (0x34).
struct Spin {
    Spin(void) {}
    PVec axis;  // offset 0x0
    f32 speed;  // offset 0xC
    RMat33 rot;   // offset 0x10
};

// Chunk::state: resting (sinking into the ground), bouncing (collides with the ground), falling (no collision).
enum ChunkState { CHUNK_RESTING = 1, CHUNK_BOUNCING = 2, CHUNK_FALLING = 3 };

// A car or terrain chunk (0x4C).
struct Chunk {
    RMat33 rot;     // offset 0x0
    PVec pos;     // offset 0x24
    PVec vel;     // offset 0x30
    f32 age;      // offset 0x3C
    s16 slot;     // offset 0x40
    s32 state;    // offset 0x44
    u8 model;     // offset 0x48
    u8 spin;      // offset 0x49
    u8 color;     // offset 0x4A
};

// A wood chunk (0x44).
struct WoodChunk {
    RMat33 rot;   // offset 0x0
    PVec pos;   // offset 0x24
    PVec vel;   // offset 0x30
    f32 age;    // offset 0x3C
    u8 model;   // offset 0x40
    u8 spin;    // offset 0x41
};

class Chunks {
public:
    virtual ~Chunks(void) {}
    virtual void Reset(void) = 0;
    virtual void Update(void) = 0;
    virtual void Draw(void) = 0;
    virtual void Spawn(const PVec* pos, const PVec* vel, int slot, int a) = 0;
};

struct CarColor {
    u32 dim;   // offset 0x0
    u32 full;  // offset 0x4
};

class CarChunks : public Chunks {
public:
public:
    CarChunks(ValueNode* vn, const char* base);
    virtual ~CarChunks(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void Draw(void);
    virtual void Spawn(const PVec* pos, const PVec* vel, int slot, int color);
    void LoadModels(const char* base);
    void FreeModels(void);
    void InitColors(void);
    void Step(void);

    f32 grav;               // offset 0x4
    s32 models[8];          // offset 0x8
    s32 numModels;          // offset 0x28
    Chunk chunks[160];      // offset 0x2C
    s32 count;              // offset 0x2FAC
    CarColor colors[8];     // offset 0x2FB0
};

class TerrainChunks : public Chunks {
public:
    TerrainChunks(ValueNode* vn, const char* base, int inst, const char* remap);
    virtual ~TerrainChunks(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void Draw(void);
    virtual void Spawn(const PVec* pos, const PVec* vel, int slot, int a);
    void LoadModels(const char* base, int inst, const char* remap);
    void FreeModels(void);
    void Step(void);

    f32 grav;               // offset 0x4
    s32 models[8];          // offset 0x8
    s32 numModels;          // offset 0x28
    Chunk chunks[256];      // offset 0x2C
    s32 count;              // offset 0x4C2C
};

class WoodChunks : public Chunks {
public:
    WoodChunks(ValueNode* vn, const char* base, int inst, const char* remap);
    virtual ~WoodChunks(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void Draw(void);
    virtual void Spawn(const PVec* pos, const PVec* vel, int slot, int a);
    void LoadModels(const char* base, int inst, const char* remap);
    void FreeModels(void);
    void Step(void);

    f32 grav;                // offset 0x4
    s32 models[8];           // offset 0x8
    s32 numModels;           // offset 0x28
    WoodChunk chunks[128];   // offset 0x2C
    s32 count;               // offset 0x222C
};

struct BucketEntry {
    char name[0x10];  // offset 0x0
    Chunks* sys;      // offset 0x10
    s32 refs;         // offset 0x14
};

struct Bucket {
    Bucket(void) { count = 0; }
    void Clear(void);
    void Reset(void);
    int Find(const char* name, int* idx);
    void Add(Chunks* sys, const char* name);
    int Release(Chunks* sys);

    BucketEntry entries[16];  // offset 0x0
    s32 count;                // offset 0x180
};

struct TypeName {
    const char* name;
    s32 type;
};

struct ChunkTypeTable {
    TypeName t[3];
};

// A texture remap request (0x2C).
struct TexRemap {
    char name[0x10];     // offset 0x0
    s32 id;              // offset 0x10
    char newName[0x10];  // offset 0x14
    u8 pad24[8];
};

extern "C" {
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);
int RandomInt(int seed, int range);
f32 GetWorldTime(void);
f32 GetWorldFrameTime(void);
void GamePanic(const char* fmt, ...);
ValueNode* FindTrackEffectNode(const char* name);
ModelInfo* LoadModelInfo(const char* model);
void ReleaseModelInfo(ModelInfo* m);
const char* GetImageRefName(const u8* tex);
void AddModelRemaps(TexRemap* r, int n);
int SafeSprintf(char* buf, int size, const char* fmt, ...);
int ResourceExists(const char* name);
s32 mrModelLoad(const char* model, int a, int b);
void mrModelUnload(s32 model);
u32 SetRenderAmbientColor(u32 color);
u32 SetRenderLightColor(u32 color);
void DrawWholeModel(s32 model, const Chunk* c);
int EfxRandomMod(int n);
void fn_801E9DD4(const char* a, const char* b);
void fn_801E9DD8(void);
int GetGroundAt(s16* slot, PVec* hit, PVec* n, s32* id);
}

extern f32 __float_epsilon[];
extern CarModel* gCarModels[8];

const char* lbl_8055C958 = "Andrew";
const char* lbl_8055C964 = "chunk";


ModuleTag lbl_8055F760;
Spin lbl_804B4030[6];
Bucket gChunkSystems;

static inline f32 Rand(f32 lo, f32 hi) { return GetRandomFloatInRange(0, lo, hi); }

extern "C" {

void ClearFrameBuffer(void) { gChunkSystems.Clear(); }

static inline f64 Rest(f32 x, f32 used) { return sqrt(1.0f - x * x - used); }

void InitChunkSpins(void) {
    Spin* s = lbl_804B4030;
    for (int i = 0; i < 6; i++, s++) {
        f32 x = Rand(-1.0f, 1.0f);
        f32 r = Rest(x, 0.0f);
        f32 y = Rand(-(f32)Rest(x, 0.0f), r);
        f32 y2 = y * y;
        f32 z = Rest(x, y2);
        f32 sign = Rand(-1.0f, 1.0f) > 0.0f ? 1.0f : -1.0f;
        PVec a;
        a.x = x;
        a.y = y;
        a.z = z * sign;
        s->axis = a;
        s->speed = Rand(3.0f, 10.0f);
    }
}

void fn_80292618(void) {}

void fn_8029261C(void) { gChunkSystems.Reset(); }

void ResetChunkSystems(void) {
    for (int i = 0; i < gChunkSystems.count; i++) {
        gChunkSystems.entries[i].sys->Reset();
    }
}

/* Helper names unproven: one matrix row and a square, values by value (arguments right to left). */
static inline void SetRow(RVec3& v, f32 x, f32 y, f32 z) {
    v.x = x;
    v.y = y;
    v.z = z;
}

void UpdateSpinRotations(void) {
    f32 t = GetWorldTime();
    Spin* s = lbl_804B4030;
    for (int i = 0; i < 6; i++, s++) {
        PVec v;
        // NOTE (form unproven, verdict: legitimate source): the declaration order z, x, sn, y gives retail's saved float registers; the source form is
        // unproven. The rows through by-value setters and the by-value square are the natural part (98.91).
        f32 z;
        f32 x;
        f32 sn;
        f32 y;
        v.x = s->axis.x * (t * s->speed);
        v.y = s->axis.y * (t * s->speed);
        v.z = s->axis.z * (t * s->speed);
        f32 ang = PSVECMag((const Vec*)&v);
        if (ang > 0.0001f) {
            f32 inv = 1.0f / ang;
            x = inv * v.x;
            y = inv * v.y;
            z = inv * v.z;
            sn = (f32)sin(ang);
            f32 k;
            f32 c = cos(ang);
            k = 1.0f - c;
            SetRow(s->rot.x, c + k * Sq(x), y * (k * x) + sn * z, z * (k * x) - sn * y);
            SetRow(s->rot.y, y * (k * x) - sn * z, c + k * Sq(y), z * (k * y) + sn * x);
            const f32 zz = z * z;
            const f32 diagonal = c + k * zz;
            SetRow(s->rot.z, z * (k * x) + sn * y, z * (k * y) - sn * x, diagonal);
        } else {
            s->rot.x.x = 1.0f;
            s->rot.x.y = 0.0f;
            s->rot.x.z = 0.0f;
            s->rot.y.x = 0.0f;
            s->rot.y.y = 1.0f;
            s->rot.y.z = 0.0f;
            s->rot.z.x = 0.0f;
            s->rot.z.y = 0.0f;
            s->rot.z.z = 1.0f;
        }
    }
    for (int j = 0; j < gChunkSystems.count; j++) {
        gChunkSystems.entries[j].sys->Update();
    }
}

void DrawAllChunkSystems(void) {
    for (int i = 0; i < gChunkSystems.count; i++) {
        gChunkSystems.entries[i].sys->Draw();
    }
}

Chunks* CreateChunkSystem(ValueNode* vn, int type, const char* base, int inst, const char* remap) {
    switch (type) {
    case 1:
        return new ("car chunk sys") CarChunks(vn, base);
    case 2:
        return new ("ter chunk sys") TerrainChunks(vn, base, inst, remap);
    case 3:
        return new ("wood chunk sys") WoodChunks(vn, base, inst, remap);
    default:
        GamePanic("chunk: invalid chunk type %d", type);
        return 0;
    }
}

Chunks* fn_802929D8(int type, const char* base, int inst, const char* remap) {
    return CreateChunkSystem(0, type, base, inst, remap);
}

int ParseChunkTypeName(const char* name);

Chunks* GetOrCreateChunkSystem(const char* name) {
    int idx = -1;
    if (gChunkSystems.Find(name, &idx)) {
        gChunkSystems.entries[idx].refs++;
        return gChunkSystems.entries[idx].sys;
    }
    ValueNode* vn = FindTrackEffectNode(name);
    if (!vn) {
        GamePanic("chunk: could not find table %s", name);
    }
    int type = ParseChunkTypeName(vn->GetValue("type"));
    const char* base = vn->GetValue("model_base");
    int inst = vn->GetInt("instance", 0);
    Chunks* sys = CreateChunkSystem(vn, type, base, inst, vn->GetString("remap_texture", 0));
    gChunkSystems.Add(sys, name);
    return sys;
}

void ReleaseChunkSystem(Chunks* sys) {
    if (gChunkSystems.Release(sys)) {
        delete sys;
    }
}

static inline f32 AbsF(f32 v) {
    double a = __fabs(v);
    return a;
}

int BounceChunkOffPlane(PVec* pos, PVec* vel, const PVec* hit, const PVec* n) {
    PVec d;
    d.x = pos->x - hit->x;
    d.y = pos->y - hit->y;
    d.z = pos->z - hit->z;
    f32 dist = PSVECDotProduct((const Vec*)&d, (const Vec*)n);
    if (dist < 0.0f) {
        f32 vn = PSVECDotProduct((const Vec*)vel, (const Vec*)n);
        f32 back = -dist;
        pos->x = pos->x + n->x * back;
        pos->y = pos->y + n->y * back;
        pos->z = pos->z + n->z * back;
        f32 k = 0.4f * AbsF(vn) - vn;
        vel->x = vel->x + n->x * k;
        vel->y = vel->y + n->y * k;
        vel->z = vel->z + n->z * k;
        return 1;
    }
    return 0;
}

void RemapModelTexture(const char* model, int id, const char* tex) {
    ModelInfo* m = LoadModelInfo(model);
    TexRemap r;
    memset(&r, 0, sizeof(r));
    SafeStrCopy(r.newName, tex, 16);
    r.id = id;
    for (int i = 0; i < m->nElems; i++) {
        SafeStrCopy(r.name, GetImageRefName((u8*)m->elems + i * 0x10), 16);
        AddModelRemaps(&r, 1);
    }
    ReleaseModelInfo(m);
}

int ParseChunkTypeName(const char* name) {
    TypeName t[3] = {{"car", 1}, {"terrain", 2}, {"wood", 3}};
    for (u32 i = 0; i < 3; i++) {
        if (strcmp(name, t[i].name) == 0) {
            return t[i].type;
        }
    }
    GamePanic("chunk: invalid type '%s'", name);
    return 0;
}
}

void Bucket::Clear(void) { count = 0; }

void Bucket::Reset(void) { count = 0; }

int Bucket::Find(const char* name, int* idx) {
    for (int i = 0; i < count; i++) {
        if (strncasecmp(name, entries[i].name, 15) == 0) {
            *idx = i;
            return 1;
        }
    }
    return 0;
}

void Bucket::Add(Chunks* sys, const char* name) {
    SafeStrCopy(entries[count].name, name, 16);
    entries[count].sys = sys;
    entries[count].refs = 1;
    count++;
}

int Bucket::Release(Chunks* sys) {
    for (int i = 0; i < count; i++) {
        if (entries[i].sys == sys) {
            return --entries[i].refs == 0;
        }
    }
    GamePanic("chunk: could not find system %x in bucket", sys);
    return 0;
}

CarChunks::CarChunks(ValueNode* vn, const char* base) {
    LoadModels(base);
    InitColors();
    grav = 1.0f;
    if (vn) {
        grav = vn->GetFloat("grav_f", grav);
    }
    count = 0;
}

CarChunks::~CarChunks(void) { FreeModels(); }

void CarChunks::Reset(void) { count = 0; }

void CarChunks::Update(void) {
    if ((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0]) {
        return;
    }
    Step();
}

void CarChunks::Draw(void) {
    Chunk* c;
    u32 c0 = SetRenderAmbientColor(0);
    u32 c1 = SetRenderLightColor(0);
    c = chunks;
    for (int i = 0; i < count; c++, i++) {
        SetRenderAmbientColor(colors[c->color].dim);
        SetRenderLightColor(colors[c->color].full);
        DrawWholeModel(models[c->model], c);
    }
    SetRenderLightColor(c1);
    SetRenderAmbientColor(c0);
}

void CarChunks::Spawn(const PVec* pos, const PVec* vel, int slot, int color) {
    if (count >= 160 || !numModels) {
        return;
    }
    Chunk* c = &chunks[count];
    int s = RandomInt(0, 6);
    c->pos = *pos;
    c->rot = lbl_804B4030[s].rot;
    c->vel = *vel;
    c->age = 0.0f;
    c->slot = slot;
    c->state = EfxRandomMod(3) ? CHUNK_BOUNCING : CHUNK_FALLING;
    c->model = EfxRandomMod(numModels);
    c->spin = s;
    c->color = color;
    count++;
}

void CarChunks::LoadModels(const char* base) {
    char name[32];
    for (numModels = 0; numModels < 8; numModels++) {
        SafeSprintf(name, sizeof(name), "%s%d.mod", base, numModels + 1);
        if (!ResourceExists(name)) {
            break;
        }
        models[numModels] = mrModelLoad(name, 0, 0);
    }
    for (int i = numModels; i < 8; i++) {
        models[i] = -1;
    }
}

void CarChunks::FreeModels(void) {
    for (int i = 0; i < numModels; i++) {
        mrModelUnload(models[i]);
        models[i] = -1;
    }
}

static inline int Dim(u32 c) {
    int v = 0.5f * (f32)(c & 0xFF);
    return v > 0xFF ? 0xFF : v;
}


static inline CarModel* CarAt(u32 i) { return i < 8 ? gCarModels[i] : 0; }

void CarChunks::InitColors(void) {
    u32 i;
    for (i = 0; CarAt(i) != 0; i++) {
        const struct { u32 value; } full = {(u32)CarAt(i)->color};
        colors[i].dim = ARGB(0xFF, Dim(full.value >> 16), Dim(full.value >> 8), Dim(full.value));
        colors[i].full = full.value;
    }
}

void CarChunks::Step(void) {
    f32 dt = GetWorldFrameTime();
    f32 drag = 1.0f - 0.2f * dt;
    fn_801E9DD4(lbl_8055C958, lbl_8055C964);
    Chunk* in = chunks;
    Chunk* out = chunks;
    int n = 0;
    for (int i = 0; i < count; i++, in++) {
        f32 age = in->age;
        if (age < 0.0f || age >= 5.0f) {
            continue;
        }
        f32 nage = age + dt;
        u8 spin = in->spin;
        s32 state = in->state;
        PVec v;
        v.x = in->vel.x * drag;
        v.y = in->vel.y * drag;
        v.z = in->vel.z * drag;
        v.y = v.y - 9.81f * dt * grav;
        PVec p = in->pos;
        s16 slot = in->slot;
        if (state == 2) {
            p.x = p.x + v.x * dt;
            p.y = p.y + v.y * dt;
            p.z = p.z + v.z * dt;
            PVec hit = p;
            PVec nrm;
            nrm.x = 0.0f;
            nrm.y = 1.0f;
            nrm.z = 0.0f;
            s32 id = 0;
            if (GetGroundAt(&slot, &hit, &nrm, &id)) {
                if (BounceChunkOffPlane(&p, &v, &hit, &nrm)) {
                    spin = EfxRandomMod(6);
                    if (v.y < 0.2f) {
                        nage = 0.0f;
                        state = 1;
                    }
                }
            } else {
                state = 3;
            }
        } else if (state == 3) {
            p.x = p.x + v.x * dt;
            p.y = p.y + v.y * dt;
            p.z = p.z + v.z * dt;
        } else {
            if (!(nage < 2.0f)) {
                continue;
            }
            if (nage > 0.0f) {
                p.y = p.y - 0.0762f * dt;
            }
            v.x = 0.0f;
            v.y = 0.0f;
            v.z = 0.0f;
        }
        out->pos = p;
        int fly = state == 2 || state == 3;
        const RMat33* rot = fly ? &lbl_804B4030[spin].rot : &in->rot;
        out->rot = *rot;
        out->vel = v;
        out->age = nage;
        out->slot = slot;
        out->state = state;
        out->model = in->model;
        out->spin = spin;
        out->color = in->color;
        out++;
        n++;
    }
    count = n;
    fn_801E9DD8();
}

extern "C" void RemapModelTexture(const char* model, int id, const char* tex);

TerrainChunks::TerrainChunks(ValueNode* vn, const char* base, int inst, const char* remap) {
    LoadModels(base, inst, remap);
    grav = 2.1f;
    if (vn) {
        grav = vn->GetFloat("grav_f", grav);
    }
    count = 0;
}

TerrainChunks::~TerrainChunks(void) { FreeModels(); }

void TerrainChunks::Reset(void) { count = 0; }

void TerrainChunks::Update(void) {
    if ((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0]) {
        return;
    }
    Step();
}

void TerrainChunks::Draw(void) {
    Chunk* c = chunks;
    for (int i = 0; i < count; c++, i++) {
        DrawWholeModel(models[c->model], c);
    }
}

void TerrainChunks::Spawn(const PVec* pos, const PVec* vel, int slot, int a) {
    if (count >= 256) {
        return;
    }
    Chunk* c = &chunks[count];
    int s = RandomInt(0, 6);
    c->pos = *pos;
    c->rot = lbl_804B4030[s].rot;
    c->vel = *vel;
    c->age = 0.0f;
    c->slot = slot;
    c->state = 2;
    c->model = RandomInt(0, numModels);
    c->spin = s;
    count++;
}

void TerrainChunks::LoadModels(const char* base, int inst, const char* remap) {
    char name[32];
    for (numModels = 0; numModels < 8; numModels++) {
        SafeSprintf(name, sizeof(name), "%s%d.mod", base, numModels + 1);
        if (!ResourceExists(name)) {
            break;
        }
        if (remap && remap[0]) {
            RemapModelTexture(name, inst, remap);
        }
        models[numModels] = mrModelLoad(name, inst, 0);
    }
    for (int i = numModels; i < 8; i++) {
        models[i] = -1;
    }
}

void TerrainChunks::FreeModels(void) {
    for (int i = 0; i < numModels; i++) {
        mrModelUnload(models[i]);
        models[i] = -1;
    }
}

void TerrainChunks::Step(void) {
    f32 dt = GetWorldFrameTime();
    f32 drag = 1.0f - 0.2f * dt;
    fn_801E9DD4(lbl_8055C958, lbl_8055C964);
    Chunk* in = chunks;
    Chunk* out = chunks;
    int n = 0;
    for (int i = 0; i < count; i++, in++) {
        f32 age = in->age;
        if (age < 0.0f || age >= 5.0f) {
            continue;
        }
        f32 nage = age + dt;
        u8 spin = in->spin;
        s32 state = in->state;
        PVec v;
        v.x = in->vel.x * drag;
        v.y = in->vel.y * drag;
        v.z = in->vel.z * drag;
        v.y = v.y - 9.81f * dt * grav;
        PVec p = in->pos;
        s16 slot = in->slot;
        if (state == 2) {
            p.x = p.x + v.x * dt;
            p.y = p.y + v.y * dt;
            p.z = p.z + v.z * dt;
            PVec hit = p;
            PVec nrm;
            nrm.x = 0.0f;
            nrm.y = 1.0f;
            nrm.z = 0.0f;
            s32 id = 0;
            if (GetGroundAt(&slot, &hit, &nrm, &id)) {
                if (BounceChunkOffPlane(&p, &v, &hit, &nrm)) {
                    spin = EfxRandomMod(6);
                    if (v.y < 0.2f) {
                        nage = 0.0f;
                        state = 1;
                    }
                }
            } else {
                state = 3;
            }
        } else if (state == 3) {
            p.x = p.x + v.x * dt;
            p.y = p.y + v.y * dt;
            p.z = p.z + v.z * dt;
        } else {
            if (!(nage < 2.0f)) {
                continue;
            }
            if (nage > 0.0f) {
                p.y = p.y - 0.0762f * dt;
            }
            v.x = 0.0f;
            v.y = 0.0f;
            v.z = 0.0f;
        }
        out->pos = p;
        int fly = state == 2 || state == 3;
        const RMat33* rot = fly ? &lbl_804B4030[spin].rot : &in->rot;
        out->rot = *rot;
        out->vel = v;
        out->age = nage;
        out->slot = slot;
        out->state = state;
        out->model = in->model;
        out->spin = spin;
        out++;
        n++;
    }
    count = n;
    fn_801E9DD8();
}

WoodChunks::WoodChunks(ValueNode* vn, const char* base, int inst, const char* remap) {
    LoadModels(base, inst, remap);
    grav = 1.0f;
    if (vn) {
        grav = vn->GetFloat("grav_f", grav);
    }
    count = 0;
}

WoodChunks::~WoodChunks(void) { FreeModels(); }

void WoodChunks::Reset(void) { count = 0; }

void WoodChunks::Update(void) {
    if ((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0]) {
        return;
    }
    Step();
}

void WoodChunks::Draw(void) {
    WoodChunk* c = chunks;
    for (int i = 0; i < count; c++, i++) {
        DrawWholeModel(models[c->model], (const Chunk*)c);
    }
}

void WoodChunks::Spawn(const PVec* pos, const PVec* vel, int slot, int a) {
    if (count >= 128 || !numModels) {
        return;
    }
    WoodChunk* c = &chunks[count];
    int s = RandomInt(0, 6);
    c->pos = *pos;
    c->rot = lbl_804B4030[s].rot;
    c->vel = *vel;
    c->age = 0.0f;
    c->model = EfxRandomMod(numModels);
    c->spin = s;
    count++;
}

void WoodChunks::LoadModels(const char* base, int inst, const char* remap) {
    char name[32];
    for (numModels = 0; numModels < 8; numModels++) {
        SafeSprintf(name, sizeof(name), "%s%d.mod", base, numModels + 1);
        if (!ResourceExists(name)) {
            break;
        }
        if (remap && remap[0]) {
            RemapModelTexture(name, inst, remap);
        }
        models[numModels] = mrModelLoad(name, inst, 0);
    }
    for (int i = numModels; i < 8; i++) {
        models[i] = -1;
    }
}

void WoodChunks::FreeModels(void) {
    for (int i = 0; i < numModels; i++) {
        mrModelUnload(models[i]);
        models[i] = -1;
    }
}

void WoodChunks::Step(void) {
    f32 dt = GetWorldFrameTime();
    f32 drag = 1.0f - 1.5f * dt;
    WoodChunk* in = chunks;
    WoodChunk* out = chunks;
    for (int i = 0; i < count; i++, in++) {
        if (in->age < 0.0f || in->age >= 5.0f) {
            continue;
        }
        PVec v;
        v.x = in->vel.x * drag;
        v.y = in->vel.y * drag;
        v.z = in->vel.z * drag;
        v.y -= 9.81f * dt * grav;
        out->pos.x = in->pos.x + v.x * dt;
        out->pos.y = in->pos.y + v.y * dt;
        out->pos.z = in->pos.z + v.z * dt;
        out->rot = lbl_804B4030[in->spin].rot;
        out->vel = v;
        out->age = in->age + dt;
        out->model = in->model;
        out->spin = in->spin;
        out++;
    }
    count = out - chunks;
}
