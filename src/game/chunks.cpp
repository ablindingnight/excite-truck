// Makes debris tumble after a crash, fly off the ground under the wheels or scatter from a course object.
// Crash effects keep truck fragments in one group. Each surface with debris settings has a separate
// group of ground fragments and can give them a different texture.
// Course objects share a debris group when the first 15 characters of the group names match,
// ignoring case. When the last effect releases the group, the game releases the group's model references.
// The US effect tables name wood and ground debris. A full group cannot add new pieces.
// Each flying piece follows one of six spins shared across the race. Truck fragments use the
// truck's full colour for direct light and half brightness for ambient light.
// About one in three truck fragments skips ground checks. Wood always skips them and has stronger air drag.
// Other truck fragments and ground debris bounce when they pass below the ground.
// If a piece cannot find the ground, it falls without checking again.
// After a bounce, a piece with vertical velocity below +0.2 m/s (including downward motion) stops spinning and sinks
// for two seconds. A flying piece disappears once an update finds it at least five seconds old.
// Resetting the world clears the pieces but keeps the models and the six spins.
// Unused: two settings absent from US tables would let a named group choose a model copy or change a texture.
// Talks to: efxman, sparks, partemit, trkefx, model, ground, random.
#include "game/chunks.h"
#include "game/remap.h"
#include "game/ground.h"
#include "game/vec3_inl.h"

struct Remap;
#include "game/mem.h"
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





// A random tumble: an axis, a speed and its rotation at the current world time (0x34).
struct Spin {
    // Leaves spin setup to InitChunkSpins, which assigns an axis and speed to each of six shared spins.
    Spin(void) {}
    // Unit axis of the tumble, picked at random by InitChunkSpins when effects load.
    ValVec3 axis;  // offset 0x0
    // Tumble rate, radians per second of world time, picked from 3 to 10.
    f32 speed;  // offset 0xC
    // Tumble at the current world time. Flying chunks and all wood chunks copy it each step.
    RMat33 rot;   // offset 0x10
};

// Chunk::state: resting (sinking into the ground), bouncing (collides with the ground), falling (no collision).
enum ChunkState { CHUNK_RESTING = 1, CHUNK_BOUNCING = 2, CHUNK_FALLING = 3 };

// A car or terrain chunk (0x4C).
struct Chunk {
    // Pose: pos moves by vel; rot follows the shared spin while bouncing or falling, then stays.
    ValMatrix frame;   // offset 0x0
    // Velocity per second: drag (1 - 0.2 dt) and grav act on it; zeroed once the chunk rests.
    ValVec3 vel;  // offset 0x30
    // Seconds, set back to 0 on coming to rest; dropped at 2 s resting, or once 5 s is reached in flight.
    f32 age;      // offset 0x3C
    // Ground hint from Spawn, passed to GetGroundAt, which zeroes it without reading it.
    s16 groundFlags;  // offset 0x40
    // ChunkState: 1 resting (sinking), 2 bouncing, 3 falling (no ground test).
    s32 state;    // offset 0x44
    // Index into the system's models, picked at random by Spawn.
    u8 model;     // offset 0x48
    // Index of the gChunkSpins tumble; a new one is rolled on every bounce.
    u8 spin;      // offset 0x49
    // Car number given to Spawn; CarChunks::Draw lights the chunk with colors[color].
    u8 color;     // offset 0x4A
};

// A wood chunk (0x44).
struct WoodChunk {
    // Pose: pos moves by vel and rot copies the shared spin, every step.
    ValMatrix frame;  // offset 0x0
    // Velocity per second: drag (1 - 1.5 dt) and grav act on it.
    ValVec3 vel;  // offset 0x30
    // Seconds since spawn; the chunk is dropped once it reaches 5.
    f32 age;    // offset 0x3C
    // Index into WoodChunks::models, picked at random by Spawn.
    u8 model;   // offset 0x40
    // Index of the gChunkSpins tumble picked by Spawn; it never changes, as wood does not bounce.
    u8 spin;    // offset 0x41
};


struct CarColor {
    // Opaque half-brightness copy of full; Draw uses it as the ambient colour of that car's chunks.
    u32 dim;   // offset 0x0
    // The car's own colour; Draw uses it as the light colour of that car's chunks.
    u32 full;  // offset 0x4
};

class CarChunks : public Chunks {
public:
public: CarChunks(ValueNode* node, const char* base);
    virtual ~CarChunks(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void Draw(void);
    virtual void Spawn(const ValVec3* pos, const ValVec3* vel, int groundFlags, int color);
    void LoadModels(const char* base);
    void FreeModels(void);
    void InitColors(void);
    void Step(void);

    // Gravity factor: stays 1, as the one car system (debris) is made without a value node.
    f32 grav;               // offset 0x4
    // Model handles for debris1.mod to debris8.mod (the one system's base), -1 where a slot is unused.
    s32 models[8];          // offset 0x8
    // Models loaded, 0 to 8, counted up to the first missing file; Spawn adds nothing when it is 0.
    s32 numModels;          // offset 0x28
    Chunk chunks[160];      // offset 0x2C
    // Live chunks, packed at the front of chunks by Step; Spawn adds none once it is 160.
    s32 count;              // offset 0x2FAC
    // Colour pair by car number, filled once by InitColors when the system is made.
    CarColor colors[8];     // offset 0x2FB0
};

class TerrainChunks : public Chunks {
public:
    TerrainChunks(ValueNode* node, const char* base, int inst, const char* remap);
    virtual ~TerrainChunks(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void Draw(void);
    virtual void Spawn(const ValVec3* pos, const ValVec3* vel, int groundFlags, int color);
    void LoadModels(const char* base, int inst, const char* remap);
    void FreeModels(void);
    void Step(void);

    // Gravity factor: 2.1 unless an emitter table gives grav_f; surface chunks pass no table.
    f32 grav;               // offset 0x4
    // Model handles for <base>1.mod and on ("terchunk" or a table's model_base), -1 where unused.
    s32 models[8];          // offset 0x8
    // Models loaded, 0 to 8, up to the first missing file; this pool's Spawn, unlike the others, does not test for 0.
    s32 numModels;          // offset 0x28
    Chunk chunks[256];      // offset 0x2C
    // Live chunks, packed at the front of chunks by Step; Spawn adds none once it is 256.
    s32 count;              // offset 0x4C2C
};

class WoodChunks : public Chunks {
public:
    WoodChunks(ValueNode* node, const char* base, int inst, const char* remap);
    virtual ~WoodChunks(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void Draw(void);
    virtual void Spawn(const ValVec3* pos, const ValVec3* vel, int groundFlags, int color);
    void LoadModels(const char* base, int inst, const char* remap);
    void FreeModels(void);
    void Step(void);

    // Gravity factor: 1 unless the emitter table gives grav_f.
    f32 grav;                // offset 0x4
    // Model handles for <base>1.mod and on (the effect table's model_base), -1 where unused.
    s32 models[8];           // offset 0x8
    // Models loaded, 0 to 8, counted up to the first missing file; Spawn adds nothing when it is 0.
    s32 numModels;           // offset 0x28
    WoodChunk chunks[128];   // offset 0x2C
    // Live chunks, packed at the front of chunks by Step; Spawn adds none once it is 128.
    s32 count;               // offset 0x222C
};

struct BucketEntry {
    // Track effect table the system was made from; Find matches 15 characters, ignoring case.
    char name[0x10];  // offset 0x0
    Chunks* sys;      // offset 0x10
    // Users of the system: GetOrCreateChunkSystem adds one; at 0 after Release the system is deleted.
    s32 refs;         // offset 0x14
};

struct Bucket {
    // Starts the shared chunk registry with no occupied slots in its 16-entry array.
    Bucket(void) { count = 0; }
    void Clear(void);
    void Reset(void);
    int Find(const char* name, int* idx);
    void Add(Chunks* sys, const char* name);
    int Release(Chunks* sys);

    // Shared systems by table name; the first count are in use. Release never removes an entry.
    BucketEntry entries[16];  // offset 0x0
    // Entries in use: Add never checks for 16, and only Clear and Reset lower it.
    s32 count;                // offset 0x180
};

struct TypeName {
    // "car", "terrain" or "wood": compared case-sensitively with an effect table's type value.
    const char* name;
    // The ChunkType for that name: 1 car, 2 terrain, 3 wood.
    s32 type;
};

// Owner and category for the car and terrain Steps' profile zone; BeginProfileZone is empty.
const char* gChunkOwnerName = "Andrew";
const char* gChunkProfileCategory = "chunk";


Spin gChunkSpins[6];
Bucket gChunkSystems;

// Uses stream zero for the spin axis components, the sign of z and a speed between 3 and 10.
static inline f32 Rand(f32 lo, f32 hi) { return GetRandomFloatInRange(0, lo, hi); }

// Starts effects setup with an empty chunk registry by clearing its entry count.
void ClearChunkSystems(void) { gChunkSystems.Clear(); }

// Computes the remaining length for a unit spin axis, first to bound y and then to get the magnitude of z.
static inline f32 Rest(f32 x, f32 used) { return sqrt(1.0f - Sq(x) - used); }

// Picks gChunkSpins' six random tumbles, each a random unit axis and speed (LoadAllEffects calls it).
void InitChunkSpins(void) {
    Spin* spin = gChunkSpins;
    for (int i = 0; i < 6; i++, spin++) {
        f32 x = Rand(-1.0f, 1.0f);
        f32 y = Rand(-Rest(x, 0.0f), Rest(x, 0.0f));
        f32 z = Rest(x, Sq(y));
        f32 sign = Rand(-1.0f, 1.0f) > 0.0f ? 1.0f : -1.0f;
        ValVec3 a;
        a.x = x;
        a.y = y;
        a.z = z * sign;
        spin->axis = a;
        spin->speed = Rand(3.0f, 10.0f);
    }
}

// Leaves all six static spin records intact when effects shut down.
void EndChunkSpins(void) {}

// Drops the list of registered chunk systems at shutdown without calling their individual reset methods.
void ResetChunkSystemList(void) { gChunkSystems.Reset(); }

// Resets each registered chunk system while keeping the systems in the list.
void ResetChunkSystems(void) {
    for (int i = 0; i < gChunkSystems.count; i++) {
        gChunkSystems.entries[i].sys->Reset();
    }
}

// Turns each of the six spins to world time times its speed about its axis, then updates each system in gChunkSystems.
void UpdateChunkSystems(void) {
    f32 t = GetWorldTime();
    Spin* spin = gChunkSpins;
    for (int i = 0; i < 6; i++, spin++) {
        ValVec3 v;
        v.x = spin->axis.x * (t * spin->speed);
        v.y = spin->axis.y * (t * spin->speed);
        v.z = spin->axis.z * (t * spin->speed);
        SetRotVec(spin->rot, v);
    }
    for (int j = 0; j < gChunkSystems.count; j++) {
        gChunkSystems.entries[j].sys->Update();
    }
}

// Calls Draw in registration order, leaving each chunk system to draw its own pieces.
void DrawAllChunkSystems(void) {
    for (int i = 0; i < gChunkSystems.count; i++) {
        gChunkSystems.entries[i].sys->Draw();
    }
}

// Makes a car (1), terrain (2) or wood (3) chunk system; node, if given, supplies only grav_f. Other types panic.
Chunks* CreateChunkSystem(ValueNode* node, int type, const char* base, int inst, const char* remap) {
    switch (type) {
    case CHUNK_TYPE_CAR:
        return new ("car chunk sys") CarChunks(node, base);
    case CHUNK_TYPE_TERRAIN:
        return new ("ter chunk sys") TerrainChunks(node, base, inst, remap);
    case CHUNK_TYPE_WOOD:
        return new ("wood chunk sys") WoodChunks(node, base, inst, remap);
    default:
        GamePanic("chunk: invalid chunk type %d", type);
        return 0;
    }
}

// Calls the chunk factory with a null value node and forwards the type, base, instance and remap.
Chunks* CreateDefaultChunkSystem(int type, const char* base, int inst, const char* remap) {
    return CreateChunkSystem(0, type, base, inst, remap);
}

int ParseChunkTypeName(const char* name);

// Returns the chunk system shared under name with one more reference, or makes one from the track effect table called
// name (panics if missing) and adds it to gChunkSystems; ParseEmitterChunk calls it for an emitter's sys_name.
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

// Drops a chunk system reference and deletes the system only when its count reaches zero.
void ReleaseChunkSystem(Chunks* sys) {
    if (gChunkSystems.Release(sys)) {
        delete sys;
    }
}

// When pos is behind the plane through hit with normal, puts it back on the plane and turns vel's normal part outward
// at 0.4 of its old size, returning 1; else returns 0. The car and terrain chunk Steps call it.
int BounceChunkOffPlane(ValVec3* pos, ValVec3* vel, const ValVec3* hit, const ValVec3* normal) {
    ValVec3 d;
    SubtractVec3(&d, *pos, *hit);
    f32 dist = PSVECDotProduct(&d, normal);
    if (dist < 0.0f) {
        f32 vn = PSVECDotProduct(vel, normal);
        f32 back = -dist;
        AddScaledVec3(pos, *pos, *normal, back);
        f32 a = AbsD(vn);
        f32 k = 0.4f * a - vn;
        AddScaledVec3(vel, *vel, *normal, k);
        return 1;
    }
    return 0;
}

// Remaps every image that model's elements use to tex for instance id; the terrain and wood LoadModels call it first.
void RemapModelTexture(const char* model, int id, const char* tex) {
    ModelInfo* info = LoadModelInfo(model);
    Remap remap;
    memset(&remap, 0, sizeof(remap));
    SafeStrCopy(remap.to, tex, 16);
    remap.inst = id;
    for (int i = 0; i < info->nElems; i++) {
        SafeStrCopy(remap.from, GetImageRefName(&info->elems[i]), 16);
        AddModelRemaps(&remap, 1);
    }
    ReleaseModelInfo(info);
}

// Returns the chunk type named "car" (1), "terrain" (2) or "wood" (3), matched case-sensitively; other names panic.
int ParseChunkTypeName(const char* name) {
    TypeName t[3] = {{"car", CHUNK_TYPE_CAR}, {"terrain", CHUNK_TYPE_TERRAIN}, {"wood", CHUNK_TYPE_WOOD}};
    for (u32 i = 0; i < 3; i++) {
        if (strcmp(name, t[i].name) == 0) {
            return t[i].type;
        }
    }
    GamePanic("chunk: invalid type '%s'", name);
    return 0;
}

// Makes the bucket empty for new registrations without overwriting the stored entries.
void Bucket::Clear(void) { count = 0; }

// Stops counting all entries at shutdown without decrementing their references or deleting the systems.
void Bucket::Reset(void) { count = 0; }

// Matches chunk system names without regard to case over at most
// 15 characters. Only a match writes the entry index.
int Bucket::Find(const char* name, int* idx) {
    for (int i = 0; i < count; i++) {
        if (strncasecmp(name, entries[i].name, 15) == 0) {
            *idx = i;
            return 1;
        }
    }
    return 0;
}

// Stores up to 15 name bytes plus a terminator and sys in the next entry, sets refs to 1 and increments count.
void Bucket::Add(Chunks* sys, const char* name) {
    SafeStrCopy(entries[count].name, name, 16);
    entries[count].sys = sys;
    entries[count].refs = 1;
    count++;
}

// Drops one reference to the matching chunk system. A return of one
// tells ReleaseChunkSystem to delete it. An unknown pointer panics.
int Bucket::Release(Chunks* sys) {
    for (int i = 0; i < count; i++) {
        if (entries[i].sys == sys) {
            return --entries[i].refs == 0;
        }
    }
    GamePanic("chunk: could not find system %x in bucket", sys);
    return 0;
}

// Loads the car debris models and colors and starts with no pieces.
// The optional grav_f setting overrides the gravity factor of 1.
CarChunks::CarChunks(ValueNode* node, const char* base) {
    LoadModels(base);
    InitColors();
    grav = 1.0f;
    if (node) {
        grav = node->GetFloat("grav_f", grav);
    }
    count = 0;
}

// Unloads the car debris models and sets their handles to -1 when the spark effects release the system.
CarChunks::~CarChunks(void) { FreeModels(); }

// Discards all active car debris during the spark reset while keeping the models and colors ready for new pieces.
void CarChunks::Reset(void) { count = 0; }

// Steps the chunks, unless the world frame time is 0.
void CarChunks::Update(void) {
    if (FAbs(GetWorldFrameTime()) <= FLT_EPSILON) {
        return;
    }
    Step();
}

// Draws each car chunk lit by its car's colour, half of it as ambient and all of it as light, then restores both.
void CarChunks::Draw(void) {
    Chunk* chunk;
    u32 old_ambient = SetRenderAmbientColor(0);
    u32 old_light = SetRenderLightColor(0);
    chunk = chunks;
    for (int i = 0; i < count; chunk++, i++) {
        SetRenderAmbientColor(colors[chunk->color].dim);
        SetRenderLightColor(colors[chunk->color].full);
        DrawWholeModel(models[chunk->model], &chunk->frame);
    }
    SetRenderLightColor(old_light);
    SetRenderAmbientColor(old_ambient);
}

// Adds a chunk at pos with vel, coloured like car number color, on a random spin and model; two in three bounce on the
// ground, the others fall without touching it. Nothing is added when the pool is full or there are no models.
void CarChunks::Spawn(const ValVec3* pos, const ValVec3* vel, int groundFlags, int color) {
    if (count >= 160 || !numModels) {
        return;
    }
    Chunk* chunk = &chunks[count];
    int spin_index = RandomInt(0, 6);
    chunk->frame.pos = *pos;
    chunk->frame.rot = gChunkSpins[spin_index].rot;
    chunk->vel = *vel;
    chunk->age = 0.0f;
    chunk->groundFlags = groundFlags;
    chunk->state = EfxRandomMod(3) ? CHUNK_BOUNCING : CHUNK_FALLING;
    chunk->model = EfxRandomMod(numModels);
    chunk->spin = spin_index;
    chunk->color = color;
    count++;
}

// Loads up to eight models <base>1.mod, <base>2.mod and on, stopping at the first missing one; unused slots get -1.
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

// Unloads each model in models[0..numModels - 1] via mrModelUnload and sets each slot to -1.
void CarChunks::FreeModels(void) {
    for (int i = 0; i < numModels; i++) {
        mrModelUnload(models[i]);
        models[i] = -1;
    }
}

// Halves the low color byte and rounds down to an integer.
static inline int Dim(u32 c) {
    int v = 0.5f * (c & 0xFF);
    return MinI(0xFF, v);
}


// The CarChunks constructor caches the original colour and an opaque, dimmed version for each car.
void CarChunks::InitColors(void) {
    int i;
    for (i = 0; CarAt(i) != 0; i++) {
        const u32 full = CarAt(i)->GetColor();
        colors[i].dim = ARGB(0xFF, Dim(full >> 16), Dim(full >> 8), Dim(full));
        colors[i].full = full;
    }
}

// Steps bouncing, falling and resting pieces for CarChunks::Update. Resting pieces sink and expire.
// Packs the survivors and their colours at the front of the array.
void CarChunks::Step(void) {
    // Step active car debris under drag and gravity, bouncing off terrain or sinking once settled.
    f32 dt = GetWorldFrameTime();
    f32 drag = 1.0f - 0.2f * dt;
    BeginProfileZone(gChunkOwnerName, gChunkProfileCategory);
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
        ValVec3 velocity;
        ScaleVector(&velocity, src_chunk->vel, drag);
        velocity.y = velocity.y - kGravity * dt * grav;
        ValVec3 position = src_chunk->frame.pos;
        s16 groundFlags = src_chunk->groundFlags;
        if (state == CHUNK_BOUNCING) {
            AddScaledVec3(&position, position, velocity, dt);
            ValVec3 hit = position;
            ValVec3 nrm;
            nrm.x = 0.0f;
            nrm.y = 1.0f;
            nrm.z = 0.0f;
            s32 id = 0;
            if (GetGroundAt(&groundFlags, &hit, &nrm, &id)) {
                if (BounceChunkOffPlane(&position, &velocity, &hit, &nrm)) {
                    spin = EfxRandomMod(6);
                    if (velocity.y < 0.2f) {
                        nage = 0.0f;
                        state = CHUNK_RESTING;
                    }
                }
            } else {
                state = CHUNK_FALLING;
            }
        } else if (state == CHUNK_FALLING) {
            AddScaledVec3(&position, position, velocity, dt);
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
        out->frame.pos = position;
        int fly = state == CHUNK_BOUNCING || state == CHUNK_FALLING;
        const RMat33* rot = fly ? &gChunkSpins[spin].rot : &src_chunk->frame.rot;
        out->frame.rot = *rot;
        out->vel = velocity;
        out->age = nage;
        out->groundFlags = groundFlags;
        out->state = state;
        out->model = src_chunk->model;
        out->spin = spin;
        out->color = src_chunk->color;
        out++;
        n++;
    }
    // Store the compacted surviving car debris count.
    count = n;
    EndProfileZone();
}

void RemapModelTexture(const char* model, int id, const char* tex);

// Loads terrain debris models for CreateChunkSystem and starts with no pieces.
// Gravity defaults to 2.1 unless the node overrides it.
TerrainChunks::TerrainChunks(ValueNode* node, const char* base, int inst, const char* remap) {
    LoadModels(base, inst, remap);
    grav = 2.1f;
    if (node) {
        grav = node->GetFloat("grav_f", grav);
    }
    count = 0;
}

// Unloads terrain models and sets handles to -1 on surface system deletion or the last shared emitter release.
TerrainChunks::~TerrainChunks(void) { FreeModels(); }

// Clears the active terrain pieces on reset, keeping the surface or emitter system and its models loaded.
void TerrainChunks::Reset(void) { count = 0; }

// Steps the chunks, unless the world frame time is 0.
void TerrainChunks::Update(void) {
    if (FAbs(GetWorldFrameTime()) <= FLT_EPSILON) {
        return;
    }
    Step();
}

// Draws each active chunk in chunks[0..count - 1] with DrawWholeModel.
void TerrainChunks::Draw(void) {
    Chunk* chunk = chunks;
    for (int i = 0; i < count; chunk++, i++) {
        DrawWholeModel(models[chunk->model], &chunk->frame);
    }
}

// Adds a bouncing terrain chunk at pos with vel, random spin and model, unless the pool is full; color is ignored.
void TerrainChunks::Spawn(const ValVec3* pos, const ValVec3* vel, int groundFlags, int color) {
    if (count >= 256) {
        return;
    }
    Chunk* chunk = &chunks[count];
    int spin_index = RandomInt(0, 6);
    chunk->frame.pos = *pos;
    chunk->frame.rot = gChunkSpins[spin_index].rot;
    chunk->vel = *vel;
    chunk->age = 0.0f;
    chunk->groundFlags = groundFlags;
    chunk->state = CHUNK_BOUNCING;
    chunk->model = RandomInt(0, numModels);
    chunk->spin = spin_index;
    count++;
}

// Loads up to eight models <base>1.mod and on as instance inst, stopping at the first missing one; when remap is not
// empty, each model's textures are remapped to it first. Unused slots get -1.
static inline void LoadChunkModels(s32* models, s32& numModels, const char* base, int inst, const char* remap) {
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

// Loads up to eight numbered terrain chunk models with an optional texture remap, stopping at the first gap.
void TerrainChunks::LoadModels(const char* base, int inst, const char* remap) {
    LoadChunkModels(models, numModels, base, inst, remap);
}

// Unloads each model in models[0..numModels - 1] via mrModelUnload and sets each slot to -1.
void TerrainChunks::FreeModels(void) {
    for (int i = 0; i < numModels; i++) {
        mrModelUnload(models[i]);
        models[i] = -1;
    }
}

// Steps the debris for TerrainChunks::Update, testing bounces against
// the ground and packing the surviving pieces together.
void TerrainChunks::Step(void) {
    // Step active terrain chunks under drag and gravity, bouncing off terrain or sinking once settled.
    f32 dt = GetWorldFrameTime();
    f32 drag = 1.0f - 0.2f * dt;
    BeginProfileZone(gChunkOwnerName, gChunkProfileCategory);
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
        ValVec3 velocity;
        ScaleVector(&velocity, src_chunk->vel, drag);
        velocity.y = velocity.y - kGravity * dt * grav;
        ValVec3 position = src_chunk->frame.pos;
        s16 groundFlags = src_chunk->groundFlags;
        if (state == CHUNK_BOUNCING) {
            AddScaledVec3(&position, position, velocity, dt);
            ValVec3 hit = position;
            ValVec3 nrm;
            nrm.x = 0.0f;
            nrm.y = 1.0f;
            nrm.z = 0.0f;
            s32 id = 0;
            if (GetGroundAt(&groundFlags, &hit, &nrm, &id)) {
                if (BounceChunkOffPlane(&position, &velocity, &hit, &nrm)) {
                    spin = EfxRandomMod(6);
                    if (velocity.y < 0.2f) {
                        nage = 0.0f;
                        state = CHUNK_RESTING;
                    }
                }
            } else {
                state = CHUNK_FALLING;
            }
        } else if (state == CHUNK_FALLING) {
            AddScaledVec3(&position, position, velocity, dt);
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
        out->frame.pos = position;
        int fly = state == CHUNK_BOUNCING || state == CHUNK_FALLING;
        const RMat33* rot = fly ? &gChunkSpins[spin].rot : &src_chunk->frame.rot;
        out->frame.rot = *rot;
        out->vel = velocity;
        out->age = nage;
        out->groundFlags = groundFlags;
        out->state = state;
        out->model = src_chunk->model;
        out->spin = spin;
        out++;
        n++;
    }
    // Store the compacted surviving terrain chunk count.
    count = n;
    EndProfileZone();
}

// Loads wood debris models for CreateChunkSystem and starts with no pieces.
// Gravity defaults to 1 unless the node overrides it.
WoodChunks::WoodChunks(ValueNode* node, const char* base, int inst, const char* remap) {
    LoadModels(base, inst, remap);
    grav = 1.0f;
    if (node) {
        grav = node->GetFloat("grav_f", grav);
    }
    count = 0;
}

// Unloads the wood models and clears their handles when the final emitter releases the system.
WoodChunks::~WoodChunks(void) { FreeModels(); }

// Discards all wood pieces but keeps their models. Normal updates drop pieces below age zero or at five seconds.
void WoodChunks::Reset(void) { count = 0; }

// Steps the chunks, unless the world frame time is 0.
void WoodChunks::Update(void) {
    if (FAbs(GetWorldFrameTime()) <= FLT_EPSILON) {
        return;
    }
    Step();
}

// Draws each active chunk in chunks[0..count - 1] with DrawWholeModel.
void WoodChunks::Draw(void) {
    WoodChunk* chunk = chunks;
    for (int i = 0; i < count; chunk++, i++) {
        DrawWholeModel(models[chunk->model], &chunk->frame);
    }
}

// Adds a wood chunk at pos with vel, random spin and model, unless the pool is full or has no models
// (groundFlags and color are not used).
void WoodChunks::Spawn(const ValVec3* pos, const ValVec3* vel, int groundFlags, int color) {
    if (count >= 128 || !numModels) {
        return;
    }
    WoodChunk* chunk = &chunks[count];
    int spin_index = RandomInt(0, 6);
    chunk->frame.pos = *pos;
    chunk->frame.rot = gChunkSpins[spin_index].rot;
    chunk->vel = *vel;
    chunk->age = 0.0f;
    chunk->model = EfxRandomMod(numModels);
    chunk->spin = spin_index;
    count++;
}

// Loads up to eight numbered wood chunk models with an optional texture remap, stopping at the first gap.
void WoodChunks::LoadModels(const char* base, int inst, const char* remap) {
    LoadChunkModels(models, numModels, base, inst, remap);
}

// Unloads each model in models[0..numModels - 1] via mrModelUnload and sets each slot to -1.
void WoodChunks::FreeModels(void) {
    for (int i = 0; i < numModels; i++) {
        mrModelUnload(models[i]);
        models[i] = -1;
    }
}

// Moves the chunks aged 0 to under 5 s a frame on (vel slowed by drag, pulled down by grav) and ages them by dt,
// packing them to the front; the others are dropped. It never tests the ground. (WoodChunks::Update calls it.)
void WoodChunks::Step(void) {
    f32 dt = GetWorldFrameTime();
    f32 drag = 1.0f - 1.5f * dt;
    WoodChunk* src_chunk = chunks;
    WoodChunk* out = chunks;
    for (int i = 0; i < count; i++, src_chunk++) {
        if (src_chunk->age < 0.0f || src_chunk->age >= 5.0f) {
            continue;
        }
        ValVec3 velocity;
        ScaleVector(&velocity, src_chunk->vel, drag);
        velocity.y -= kGravity * dt * grav;
        AddScaledVec3(&out->frame.pos, src_chunk->frame.pos, velocity, dt);
        out->frame.rot = gChunkSpins[src_chunk->spin].rot;
        out->vel = velocity;
        out->age = src_chunk->age + dt;
        out->model = src_chunk->model;
        out->spin = src_chunk->spin;
        out++;
    }
    count = out - chunks;
}
