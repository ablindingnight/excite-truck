// Chunk systems (0x802924E8-0x80294970): debris pieces thrown off cars, terrain and wood. Systems
// are created by name from the track effect tables ("type", "model_base", "instance",
// "remap_texture"), shared through a reference-counted bucket, and each keeps a pool of chunks that
// tumble with one of six random spins, fall, bounce once on the ground and sink away. Car chunks are
// tinted with a dimmed copy of each car's colour. Names are guesses apart from the strings.
// Main types: CarChunks, TerrainChunks, WoodChunks.
// Talks to: efxman, trkefx, model, ground, random.
#include <string.h>
#include "game/common.h"
#include "game/efxman.h"
#include "game/random.h"
#include "game/res.h"
#include "game/trkefx.h"
#include "game/world.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/modelinfo.h"
#include "game/carmodel.h"
#include <revolution/MTX/vec.h>
#include "game/rmtx.h"
#include "game/plainvec.h"
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/rotvec.h"
#include <math.h>

void* operator new(size_t size, const char* tag);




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
ModelInfo* LoadModelInfo(const char* model);
void ReleaseModelInfo(ModelInfo* model);
const char* GetImageRefName(const u8* tex);
void AddModelRemaps(TexRemap* r, int count);
void DrawWholeModel(s32 model, const Chunk* frame);
void BeginProfileZone(const char* a, const char* b);
void EndProfileZone(void);
int GetGroundAt(s16* slot, PVec* hit, PVec* n, s32* id);
}

extern f32 __float_epsilon[];
extern CarModel* gCarModels[8];

// Passed with the system name to BeginProfileZone, an empty stub in this build (ground.cpp), so
// "owner" is read from the string itself (a developer's name), not from any use.
const char* gChunkOwnerName = "Andrew";
const char* lbl_8055C964 = "chunk";


Spin gChunkSpins[6];
Bucket gChunkSystems;

static inline f32 Rand(f32 lo, f32 hi) { return GetRandomFloatInRange(0, lo, hi); }

extern "C" {

void ClearChunkSystems(void) { gChunkSystems.Clear(); }

static inline f64 Rest(f32 x, f32 used) { return sqrt(1.0f - x * x - used); }

void InitChunkSpins(void) {
    Spin* spin = gChunkSpins;
    for (int i = 0; i < 6; i++, spin++) {
        f32 x = Rand(-1.0f, 1.0f);
        f32 r = Rest(x, 0.0f);
        f32 y = Rand(-(f32)Rest(x, 0.0f), r);
        f32 z = Rest(x, Sq(y));
        f32 sign = Rand(-1.0f, 1.0f) > 0.0f ? 1.0f : -1.0f;
        PVec a;
        a.x = x;
        a.y = y;
        a.z = z * sign;
        spin->axis = a;
        spin->speed = Rand(3.0f, 10.0f);
    }
}

void EndChunkSpins(void) {}

void ResetChunkSystemList(void) { gChunkSystems.Reset(); }

void ResetChunkSystems(void) {
    for (int i = 0; i < gChunkSystems.count; i++) {
        gChunkSystems.entries[i].sys->Reset();
    }
}

void UpdateSpinRotations(void) {
    f32 t = GetWorldTime();
    Spin* spin = gChunkSpins;
    for (int i = 0; i < 6; i++, spin++) {
        PVec v;
        v.x = spin->axis.x * (t * spin->speed);
        v.y = spin->axis.y * (t * spin->speed);
        v.z = spin->axis.z * (t * spin->speed);
        SetRotVec(spin->rot, v);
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

Chunks* CreateChunkSystem(ValueNode* node, int type, const char* base, int inst, const char* remap) {
    switch (type) {
    case 1:
        return new ("car chunk sys") CarChunks(node, base);
    case 2:
        return new ("ter chunk sys") TerrainChunks(node, base, inst, remap);
    case 3:
        return new ("wood chunk sys") WoodChunks(node, base, inst, remap);
    default:
        GamePanic("chunk: invalid chunk type %d", type);
        return 0;
    }
}

Chunks* CreateDefaultChunkSystem(int type, const char* base, int inst, const char* remap) {
    return CreateChunkSystem(0, type, base, inst, remap);
}

int ParseChunkTypeName(const char* name);

Chunks* GetOrCreateChunkSystem(const char* name) {
    int idx = -1;
    if (gChunkSystems.Find(name, &idx)) {
        gChunkSystems.entries[idx].refs++;
        return gChunkSystems.entries[idx].sys;
    }
    ValueNode* node = FindTrackEffectNode(name);
    if (!node) {
        GamePanic("chunk: could not find table %s", name);
    }
    int type = ParseChunkTypeName(node->GetValue("type"));
    const char* base = node->GetValue("model_base");
    int inst = node->GetInt("instance", 0);
    Chunks* sys = CreateChunkSystem(node, type, base, inst, node->GetString("remap_texture", 0));
    gChunkSystems.Add(sys, name);
    return sys;
}

void ReleaseChunkSystem(Chunks* sys) {
    if (gChunkSystems.Release(sys)) {
        delete sys;
    }
}

int BounceChunkOffPlane(PVec* pos, PVec* vel, const PVec* hit, const PVec* normal) {
    PVec d;
    d.x = pos->x - hit->x;
    d.y = pos->y - hit->y;
    d.z = pos->z - hit->z;
    f32 dist = PSVECDotProduct(&d, normal);
    if (dist < 0.0f) {
        f32 vn = PSVECDotProduct(vel, normal);
        f32 back = -dist;
        pos->x = pos->x + normal->x * back;
        pos->y = pos->y + normal->y * back;
        pos->z = pos->z + normal->z * back;
        f32 a = AbsD(vn);
        f32 k = 0.4f * a - vn;
        vel->x = vel->x + normal->x * k;
        vel->y = vel->y + normal->y * k;
        vel->z = vel->z + normal->z * k;
        return 1;
    }
    return 0;
}

void RemapModelTexture(const char* model, int id, const char* tex) {
    ModelInfo* info = LoadModelInfo(model);
    TexRemap remap;
    memset(&remap, 0, sizeof(remap));
    SafeStrCopy(remap.newName, tex, 16);
    remap.id = id;
    for (int i = 0; i < info->nElems; i++) {
        SafeStrCopy(remap.name, GetImageRefName((u8*)info->elems + i * 0x10), 16);
        AddModelRemaps(&remap, 1);
    }
    ReleaseModelInfo(info);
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

CarChunks::CarChunks(ValueNode* node, const char* base) {
    LoadModels(base);
    InitColors();
    grav = 1.0f;
    if (node) {
        grav = node->GetFloat("grav_f", grav);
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
    Chunk* chunk;
    u32 old_ambient = SetRenderAmbientColor(0);
    u32 old_light = SetRenderLightColor(0);
    chunk = chunks;
    for (int i = 0; i < count; chunk++, i++) {
        SetRenderAmbientColor(colors[chunk->color].dim);
        SetRenderLightColor(colors[chunk->color].full);
        DrawWholeModel(models[chunk->model], chunk);
    }
    SetRenderLightColor(old_light);
    SetRenderAmbientColor(old_ambient);
}

void CarChunks::Spawn(const PVec* pos, const PVec* vel, int slot, int color) {
    if (count >= 160 || !numModels) {
        return;
    }
    Chunk* chunk = &chunks[count];
    int spin_index = RandomInt(0, 6);
    chunk->pos = *pos;
    chunk->rot = gChunkSpins[spin_index].rot;
    chunk->vel = *vel;
    chunk->age = 0.0f;
    chunk->slot = slot;
    chunk->state = EfxRandomMod(3) ? CHUNK_BOUNCING : CHUNK_FALLING;
    chunk->model = EfxRandomMod(numModels);
    chunk->spin = spin_index;
    chunk->color = color;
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
    BeginProfileZone(gChunkOwnerName, lbl_8055C964);
    Chunk* src_chunk = chunks;
    Chunk* out = chunks;
    int n = 0;
    for (int i = 0; i < count; i++, src_chunk++) {
        f32 age = src_chunk->age;
        if (age < 0.0f || age >= 5.0f) {
            continue;
        }
        f32 nage = age + dt;
        u8 spin = src_chunk->spin;
        s32 state = src_chunk->state;
        PVec velocity;
        velocity.x = src_chunk->vel.x * drag;
        velocity.y = src_chunk->vel.y * drag;
        velocity.z = src_chunk->vel.z * drag;
        velocity.y = velocity.y - 9.81f * dt * grav;
        PVec position = src_chunk->pos;
        s16 slot = src_chunk->slot;
        if (state == 2) {
            position.x = position.x + velocity.x * dt;
            position.y = position.y + velocity.y * dt;
            position.z = position.z + velocity.z * dt;
            PVec hit = position;
            PVec nrm;
            nrm.x = 0.0f;
            nrm.y = 1.0f;
            nrm.z = 0.0f;
            s32 id = 0;
            if (GetGroundAt(&slot, &hit, &nrm, &id)) {
                if (BounceChunkOffPlane(&position, &velocity, &hit, &nrm)) {
                    spin = EfxRandomMod(6);
                    if (velocity.y < 0.2f) {
                        nage = 0.0f;
                        state = 1;
                    }
                }
            } else {
                state = 3;
            }
        } else if (state == 3) {
            position.x = position.x + velocity.x * dt;
            position.y = position.y + velocity.y * dt;
            position.z = position.z + velocity.z * dt;
        } else {
            if (!(nage < 2.0f)) {
                continue;
            }
            if (nage > 0.0f) {
                position.y = position.y - 0.0762f * dt;
            }
            velocity.x = 0.0f;
            velocity.y = 0.0f;
            velocity.z = 0.0f;
        }
        out->pos = position;
        int fly = state == 2 || state == 3;
        const RMat33* rot = fly ? &gChunkSpins[spin].rot : &src_chunk->rot;
        out->rot = *rot;
        out->vel = velocity;
        out->age = nage;
        out->slot = slot;
        out->state = state;
        out->model = src_chunk->model;
        out->spin = spin;
        out->color = src_chunk->color;
        out++;
        n++;
    }
    count = n;
    EndProfileZone();
}

extern "C" void RemapModelTexture(const char* model, int id, const char* tex);

TerrainChunks::TerrainChunks(ValueNode* node, const char* base, int inst, const char* remap) {
    LoadModels(base, inst, remap);
    grav = 2.1f;
    if (node) {
        grav = node->GetFloat("grav_f", grav);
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
    Chunk* chunk = chunks;
    for (int i = 0; i < count; chunk++, i++) {
        DrawWholeModel(models[chunk->model], chunk);
    }
}

void TerrainChunks::Spawn(const PVec* pos, const PVec* vel, int slot, int a) {
    if (count >= 256) {
        return;
    }
    Chunk* chunk = &chunks[count];
    int spin_index = RandomInt(0, 6);
    chunk->pos = *pos;
    chunk->rot = gChunkSpins[spin_index].rot;
    chunk->vel = *vel;
    chunk->age = 0.0f;
    chunk->slot = slot;
    chunk->state = 2;
    chunk->model = RandomInt(0, numModels);
    chunk->spin = spin_index;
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
    BeginProfileZone(gChunkOwnerName, lbl_8055C964);
    Chunk* src_chunk = chunks;
    Chunk* out = chunks;
    int n = 0;
    for (int i = 0; i < count; i++, src_chunk++) {
        f32 age = src_chunk->age;
        if (age < 0.0f || age >= 5.0f) {
            continue;
        }
        f32 nage = age + dt;
        u8 spin = src_chunk->spin;
        s32 state = src_chunk->state;
        PVec velocity;
        velocity.x = src_chunk->vel.x * drag;
        velocity.y = src_chunk->vel.y * drag;
        velocity.z = src_chunk->vel.z * drag;
        velocity.y = velocity.y - 9.81f * dt * grav;
        PVec position = src_chunk->pos;
        s16 slot = src_chunk->slot;
        if (state == 2) {
            position.x = position.x + velocity.x * dt;
            position.y = position.y + velocity.y * dt;
            position.z = position.z + velocity.z * dt;
            PVec hit = position;
            PVec nrm;
            nrm.x = 0.0f;
            nrm.y = 1.0f;
            nrm.z = 0.0f;
            s32 id = 0;
            if (GetGroundAt(&slot, &hit, &nrm, &id)) {
                if (BounceChunkOffPlane(&position, &velocity, &hit, &nrm)) {
                    spin = EfxRandomMod(6);
                    if (velocity.y < 0.2f) {
                        nage = 0.0f;
                        state = 1;
                    }
                }
            } else {
                state = 3;
            }
        } else if (state == 3) {
            position.x = position.x + velocity.x * dt;
            position.y = position.y + velocity.y * dt;
            position.z = position.z + velocity.z * dt;
        } else {
            if (!(nage < 2.0f)) {
                continue;
            }
            if (nage > 0.0f) {
                position.y = position.y - 0.0762f * dt;
            }
            velocity.x = 0.0f;
            velocity.y = 0.0f;
            velocity.z = 0.0f;
        }
        out->pos = position;
        int fly = state == 2 || state == 3;
        const RMat33* rot = fly ? &gChunkSpins[spin].rot : &src_chunk->rot;
        out->rot = *rot;
        out->vel = velocity;
        out->age = nage;
        out->slot = slot;
        out->state = state;
        out->model = src_chunk->model;
        out->spin = spin;
        out++;
        n++;
    }
    count = n;
    EndProfileZone();
}

WoodChunks::WoodChunks(ValueNode* node, const char* base, int inst, const char* remap) {
    LoadModels(base, inst, remap);
    grav = 1.0f;
    if (node) {
        grav = node->GetFloat("grav_f", grav);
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
    WoodChunk* chunk = chunks;
    for (int i = 0; i < count; chunk++, i++) {
        DrawWholeModel(models[chunk->model], (const Chunk*)chunk);
    }
}

void WoodChunks::Spawn(const PVec* pos, const PVec* vel, int slot, int a) {
    if (count >= 128 || !numModels) {
        return;
    }
    WoodChunk* chunk = &chunks[count];
    int spin_index = RandomInt(0, 6);
    chunk->pos = *pos;
    chunk->rot = gChunkSpins[spin_index].rot;
    chunk->vel = *vel;
    chunk->age = 0.0f;
    chunk->model = EfxRandomMod(numModels);
    chunk->spin = spin_index;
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
    WoodChunk* src_chunk = chunks;
    WoodChunk* out = chunks;
    for (int i = 0; i < count; i++, src_chunk++) {
        if (src_chunk->age < 0.0f || src_chunk->age >= 5.0f) {
            continue;
        }
        PVec velocity;
        velocity.x = src_chunk->vel.x * drag;
        velocity.y = src_chunk->vel.y * drag;
        velocity.z = src_chunk->vel.z * drag;
        velocity.y -= 9.81f * dt * grav;
        out->pos.x = src_chunk->pos.x + velocity.x * dt;
        out->pos.y = src_chunk->pos.y + velocity.y * dt;
        out->pos.z = src_chunk->pos.z + velocity.z * dt;
        out->rot = gChunkSpins[src_chunk->spin].rot;
        out->vel = velocity;
        out->age = src_chunk->age + dt;
        out->model = src_chunk->model;
        out->spin = src_chunk->spin;
        out++;
    }
    count = out - chunks;
}
