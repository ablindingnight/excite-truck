// Make dust, smoke, fire and similar effects from small pictures that face the camera.
// 1. Each effect has room for a fixed number of particles. Sources on the track that
//    request the same named effect share its settings and particles until the last
//    source lets go of the effect. Engine smoke has separate particle systems.
// 2. The emission rate determines when a source can add particles. At a rate of 0.25,
//    every fourth update opens a chance to add as many particles as space allows.
//    The next update ends that chance even if no source added any particles.
// 3. Remove particles older than their lifetime, oldest first. Resetting the race
//    clears all particles and restarts the wait to emit. Menu effects use a separate clock.
// 4. Draw lower priority numbers first, grouping effects that use the same texture.
//    Use each particle's age to work out position, size and color when drawing.
//    Draw plain, animated or shaded spinning pictures in batches of up to eight.
// Talks to: efxman, trkefx, partemit, trail, smoke, fire, stuntpart, texture, mrender, random.
#include "game/partman.h"
#include "game/mem.h"
#include "game/partsys.h"
#include "game/common.h"
#include "game/tvtx.h"
#include "game/plainvec.h"
#include "game/efxman.h"
#include "game/random.h"
#include "game/trkefx.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/partparams.h"
#include <revolution/MTX/vec.h>
#include <string.h>
#include "game/mathutil.h"
#include <math.h>
#include "game/clamp01.h"
#include "game/vec3_inl.h"




struct Particle {
    Particle(void);
    // Position and velocity at birth; Integrate moves them by age when drawing.
    ValVec3 pos;     // offset 0x0
    ValVec3 vel;     // offset 0xC
    // gParticleTime when added.
    f32 birth;       // offset 0x18
    // Type 0: one of four texture turns.
    u8 rot;          // offset 0x1C
    // Type 1: the starting animation frame.
    u8 frame;        // offset 0x1D
    // Type 2: start angle in 1/256 turns, and the spin rate.
    u8 spin;         // offset 0x1E
    f32 angVel;      // offset 0x20
    f32 alphaScale;  // offset 0x24
};

struct QuadBatch {
    // Prepares indices for eight quads in an empty batch. Each pair of
    // triangles shares the diagonal from vertex 0 to vertex 2.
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
    // Draws a full batch of eight quads before copying the next four
    // vertices. Flush draws any quads left at the end of the pass.
    void Add(const TVtx* quad) {
        if (n >= 8) {
            mrDrawIndexedColorTriangles(v, n * 4, idx, n * 6);
            n = 0;
        }
        for (int i = 0; i < 4; i++) {
            v[n * 4 + i] = quad[i];
        }
        n++;
    }
    // Draws a nonempty batch with four vertices and six indices per quad, then clears the quad count.
    void Flush(void) {
        if (n > 0) {
            mrDrawIndexedColorTriangles(v, n * 4, idx, n * 6);
            n = 0;
        }
    }
    TVtx v[32];   // offset 0x0
    u16 idx[48];  // offset 0x300
    s32 n;        // offset 0x360
};

struct PartSys : PartParams {
    PartSys(const PartParams* params, const char* tex);
    ~PartSys(void);
    void SetParams(const PartParams* params);
    void Reset(void);
    void Update(f32 time);
    void Draw(void);
    // Returns the system's texture ID for particle sorting and drawing.
    s32 Tex(void) const { return tex; }
    void Add(const ValVec3* pos, const ValVec3* vel, f32 angVel, f32 alphaScale);
    void EmitWithAlpha(const ValVec3* pos, const ValVec3* dir, f32 alphaScale);
    void EmitEffect(const ValVec3* pos, const ValVec3* dir, f32 scale);
    void EmitSpinning(const ValVec3* pos, const ValVec3* dir, f32 angVel);
    void Integrate(ValVec3* out, const Particle* particle, f32 age);
    void DrawSprites(Particle* particle, int n);
    void DrawAnimated(Particle* particle, int n);
    // Multiplies a grid edge index by the cell size for type 1 particles' texture coordinates.
    f32 CellOf(int n) { return n * cell; }
    void DrawRotating(Particle* particle, int n);
    // Allows emission when the accumulator reaches 1 minus FLT_EPSILON and the ring indices differ.
    int CanEmit(void) { return accum >= 1.0f - FLT_EPSILON && head != tail; }
    // Ring of cap particles, live from head up to tail; head -1 when empty.
    Particle* parts;  // offset 0x8C
    s32 head;         // offset 0x90
    s32 tail;         // offset 0x94
    s32 cap;          // offset 0x98
    // Gains spewRate each Update; 1 or more allows an emission.
    f32 accum;        // offset 0x9C
    f32 invLife;      // offset 0xA0
    s32 tex;          // offset 0xA4
    // Type 1: frames per row and column of the texture; cell is 1 / grid.
    s32 grid;         // offset 0xA8
    f32 cell;         // offset 0xAC
};

struct SysList {
    // Starts a particle system list with zero entries.
    SysList(void) { count = 0; }
    PartSys* items[64];  // offset 0x0
    s32 count;        // offset 0x100
};

struct TypeEntry {
    // Matched ignoring case on the first 15 characters.
    char name[16];  // offset 0x0
    PartSys* sys;      // offset 0x10
    s32 refs;       // offset 0x14
};

// PartTweak's base, the editing interface. Every slot is pure.
// vf18/vf1C still have bodies: empty functions that PartTweak's
// overrides call.
struct TweakBase {
    virtual ~TweakBase(void) = 0;
    virtual s32 vf0C(void) = 0;
    virtual s32 vf10(void) = 0;
    virtual int vf14(void) = 0;
    virtual void vf18(void) = 0;
    virtual void vf1C(void) = 0;
    virtual void Enable(void) = 0;
};
// Empty base destructor for the unused particle editor interface.
inline TweakBase::~TweakBase(void) {}

struct PartTweak2 {
    virtual ~PartTweak2(void);
};

struct TypeTable {
    // Starts the particle type table with no registered systems.
    TypeTable(void) { count = 0; }
    void ResetCount(void);
    void Clear(void);
    int FindByName(const char* name, s32* idx);
    TypeEntry e[64];  // offset 0x0
    s32 count;        // offset 0x600
    virtual void Add(PartSys* sys, const char* name);
    virtual int Release(PartSys* sys);
};

typedef void (PartSys::*DrawFn)(Particle*, int);

f32 gParticleTime;  // particle clock
// On from the pre-update to the post-update. PartSys::Add's warning names ParticlePreUpdate() and
// ParticlePostUpdate(); the menu pair does the same job.
u8 allow_particle_add;   // the game's name (partemit.cpp's "allow_particle_add is false")
u8 lbl_8055F73D;  // written, never read
PartSys* gFirstPartSys;  // first system in draw order
u8 gPartSysNeedsSort;     // needs sorting; written, never read
s32 lbl_8055F748;  // written, never read
u8 gParticleAddWarned;

SysList gPartSysList;    // every system, in draw order
SysList gParamPartSysList;    // systems made from explicit params
TypeTable gPartTypes;  // systems shared by table name
// A 0x200-byte buffer whose user is gone.
u8 lbl_804B3CC0[0x200];

void ClearPartSysList(SysList* systems);
void ClearSysList(SysList* systems);
void AddToPartSysList(SysList* systems, PartSys* sys);
int RemoveParticleSystem(SysList* systems, PartSys* sys);
void SortPartSysByPriority(SysList* all);
void OnPartSysCreated(const char* name, PartSys* s);
void OnParticleManagerShutdown(void);

// Two sets of entry points. The race calls ResetParticleGlobals, SortParticleSystems, ResetParticleSystems,
// ParticlePreUpdate and ParticlePostUpdate (from efxman); the car-select menu calls BeginMenuParticles,
// SortPartSystems, MenuParticlePreUpdate and MenuParticlePostUpdate (from stuntpart).

// Empties the particle system lists and the type table, and marks the systems as needing a sort (gPartSysNeedsSort,
// written, never read).
void ResetParticleGlobals(void) {
    ClearPartSysList(&gPartSysList);
    ClearPartSysList(&gParamPartSysList);
    gPartTypes.ResetCount();
    gFirstPartSys = 0;
    gPartSysNeedsSort = 1;
    lbl_8055F748 = 0;
}

// Sorts the particle systems by priority (and texture) and notes the first one.
void SortParticleSystems(void) {
    if (gPartSysList.count > 0) {
        SortPartSysByPriority(&gPartSysList);
        gFirstPartSys = gPartSysList.items[0];
    }
    gPartSysNeedsSort = 0;
}

// The menu's ResetParticleGlobals; also sets lbl_8055F73D.
void BeginMenuParticles(void) {
    ResetParticleGlobals();
    lbl_8055F73D = 1;
}

// The menu's copy of SortParticleSystems.
void SortPartSystems(void) {
    if (gPartSysList.count > 0) {
        SortPartSysByPriority(&gPartSysList);
        gFirstPartSys = gPartSysList.items[0];
    }
    gPartSysNeedsSort = 0;
}

// The menu's ParticlePreUpdate: sets the particle time to the given time (the menu passes a running total)
// and allows adding.
void MenuParticlePreUpdate(f32 time) {
    gParticleTime = time;
    allow_particle_add = 1;
}

// Clears allow_particle_add and updates each system in gPartSysList with the menu particle time.
// PartSys::Add still stores particles. The first addition with the flag clear sets gParticleAddWarned and
// calls the silent DebugPrint once across menu and world updates.
void MenuParticlePostUpdate(void) {
    allow_particle_add = 0;
    for (int i = 0; i < gPartSysList.count; i++) {
        gPartSysList.items[i]->Update(gParticleTime);
    }
}

// At race end: clears the type table and both system lists.
void ShutdownParticleManager(void) {
    OnParticleManagerShutdown();
    gPartTypes.Clear();
    ClearSysList(&gParamPartSysList);
    ClearSysList(&gPartSysList);
}

// For a race restart: sets the particle time to 0 and resets every particle system.
void ResetParticleSystems(void) {
    gParticleTime = 0.0f;
    for (int i = 0; i < gPartSysList.count; i++) {
        gPartSysList.items[i]->Reset();
    }
}

// Once a race frame, before UpdateAllEfx: sets the particle time to the world time and allows adding.
void ParticlePreUpdate(void) {
    gParticleTime = GetWorldTime();
    allow_particle_add = 1;
}

// Once per DrawWorld after the views, this clears allow_particle_add and updates each system in gPartSysList
// with the world time. PartSys::Add still stores particles. With the flag clear it sets gParticleAddWarned
// and calls the silent DebugPrint only if neither menu nor world additions have set the latch yet.
void ParticlePostUpdate(void) {
    allow_particle_add = 0;
    for (int i = 0; i < gPartSysList.count; i++) {
        gPartSysList.items[i]->Update(gParticleTime);
    }
}

// Draws every particle system, starting a new textured draw when the texture changes.
void DrawParticleSystems(int) {
    if (gFirstPartSys) {
        f32 old = SwapTexLodBias(0.0f);
        s32 tex = gFirstPartSys->Tex();
        BeginTexturedDrawWorld(tex);
        for (int i = 0; i < gPartSysList.count; i++) {
            s32 t = gPartSysList.items[i]->Tex();
            if (t != tex) {
                EndTexturedDraw();
                BeginTexturedDrawWorld(t);
                tex = t;
            }
            gPartSysList.items[i]->Draw();
        }
        EndTexturedDraw();
        SwapTexLodBias(old);
    }
}

static const char* gParticleTypeNames[3] = {"Simple", "Animated", "Rotating"};

// Makes a particle system from the parameters and adds it to both lists.
PartSys* CreateParticleSystem(const PartParams* params, const char* name, const char* tex) {
    PartSys* sys = new ("partman") PartSys(params, tex);
    AddToPartSysList(&gParamPartSysList, sys);
    AddToPartSysList(&gPartSysList, sys);
    OnPartSysCreated(name, sys);
    return sys;
}

// Removes the system from both lists and deletes it.
void DestroyParticleSystem(PartSys* sys) {
    if (RemoveParticleSystem(&gParamPartSysList, sys)) {
        RemoveParticleSystem(&gPartSysList, sys);
        delete sys;
    }
}

// Find a track effect by comparing the first 15 characters of its name, ignoring case.
// On a match, count another use and return the shared particle system. Otherwise read
// the effect's settings from the track, stopping the game if the effect is missing.
// Create a particle system, record its name and first use, add it to the draw list and return it.
PartSys* LoadParticleSystem(const char* name) {
    s32 idx = -1;
    if (gPartTypes.FindByName(name, &idx)) {
        TypeEntry* entry = &gPartTypes.e[idx];
        entry->refs++;
        return entry->sys;
    }
    PartParams params;
    ValueNode* node = FindTrackEffectNode(name);
    if (!node) {
        GamePanic("particle: could not find table %s", name);
    }
    params.Load(node);
    PartSys* sys = new ("partman") PartSys(&params, node->GetValue("texture"));
    gPartTypes.Add(sys, name);
    AddToPartSysList(&gPartSysList, sys);
    OnPartSysCreated(name, sys);
    return sys;
}

// Drop one use of the named effect. When the last use ends, remove the particle
// system from the draw list and delete it. The list of names still pairs the name
// with the deleted system's address until the game resets the list count.
void ProcessPartSystemRelease(PartSys* sys) {
    if (gPartTypes.Release(sys)) {
        RemoveParticleSystem(&gPartSysList, sys);
        delete sys;
    }
}

// EmitEffect at scale 1.
void EmitParticles(PartSys* sys, const ValVec3* pos, const ValVec3* dir) { sys->EmitEffect(pos, dir, 1.0f); }

// PartSys::EmitWithAlpha.
void EmitDustTrail(PartSys* sys, const ValVec3* pos, const ValVec3* dir, f32 alphaScale) {
    sys->EmitWithAlpha(pos, dir, alphaScale);
}

// PartSys::EmitSpinning; also used for water splashes and stunt sparks, not only trails.
void EmitParticleTrail(PartSys* sys, const ValVec3* pos, const ValVec3* dir, f32 angVel) {
    sys->EmitSpinning(pos, dir, angVel);
}

// The index of the particle type name (of 3); an unknown name is fatal.
int FindParticleTypeIndex(const char* name) {
    for (int i = 0; i < 3; i++) {
        if (strcasecmp(name, gParticleTypeNames[i]) == 0) {
            return i;
        }
    }
    GamePanic("particle: could not find type '%s'", name);
    return 3;
}

// Zeroes the whole particle parameter block before settings are filled in.
PartParams::PartParams(void) { memset(this, 0, sizeof(PartParams)); }

// Fills these params from a track effect node: "Type" (an unknown name is fatal), the count, life, spew, spread,
// motion, size, alpha and angle settings, the colour (one Bright_ ramp, Start_color to End_color, or one ramp per
// channel; tint_override fixes it), then the animation frames.
void PartParams::Load(ValueNode* node) {
    memset(this, 0, sizeof(PartParams));
    type = FindParticleTypeIndex(node->GetValue("Type"));
    maxParticles = node->GetIntValue("Max_particles");
    maxLife = node->GetFloat("Max_life");
    spewRate = node->GetFloat("Spew_rate");
    f32 xz = node->GetFloat("Random_spread_(xz)", 0.0f);
    f32 y = node->GetFloat("Random_spread_(y)", 0.0f);
    spread = ValV3(xz, y, xz);
    xz = node->GetFloat("Velocity_scale_(xz)", 0.0f);
    y = node->GetFloat("Velocity_scale_(y)", 0.0f);
    velScale = ValV3(xz, y, xz);
    upKick = node->GetFloat("Upwards_kick", 0.0f);
    angSpread = node->GetFloat("Angular_spread", 0.0f);
    priority = node->GetInt("Priority", 5);
    shading = node->GetFloat("Shading", 0.0f);
    gravity = node->GetFloat("Gravity", 0.0f);
    drag = node->GetFloat("Drag", 0.0f);
    randomRot = node->GetBool("Random_init_rot", 1);
    sizeAccel = node->GetFloat("Size_acceleration", 0.0f);
    sizeRamp = node->GetFloat("Size_ramp", 0.0f);
    sizeConst = node->GetFloat("Size_constant", 0.0f);
    alphaRamp = node->GetFloat("Alpha_ramp", 0.0f);
    alphaConst = node->GetFloat("Alpha_constant", 0.0f);
    angRamp = node->GetFloat("Angular_ramp", 0.0f);
    angConst = node->GetFloat("Angular_constant", 0.0f);
    farDist = node->GetFloat("Far_distance", 1.0f);
    nearAlpha = node->GetFloat("Near_alpha", 0.0f);
    // Either brightness key wins over color endpoints. Separate RGB settings come last.
    if (node->Has("Bright_ramp") || node->Has("Bright_constant")) {
        redRamp = greenRamp = blueRamp = node->GetFloat("Bright_ramp", 0.0f);
        redConst = greenConst = blueConst = node->GetFloat("Bright_constant", 0.0f);
    } else if (node->Has("Start_color") || node->Has("End_color")) {
        ValVec3 start = node->GetVec3Or("Start_color", ValV3(0.0f, 0.0f, 0.0f));
        ValVec3 end = node->GetVec3Or("End_color", ValV3(0.0f, 0.0f, 0.0f));
        redRamp = end.x - start.x;
        redConst = start.x;
        greenRamp = end.y - start.y;
        greenConst = start.y;
        blueRamp = end.z - start.z;
        blueConst = start.z;
    } else {
        redRamp = node->GetFloat("Red_ramp", 0.0f);
        redConst = node->GetFloat("Red_constant", 0.0f);
        greenRamp = node->GetFloat("Green_ramp", 0.0f);
        greenConst = node->GetFloat("Green_constant", 0.0f);
        blueRamp = node->GetFloat("Blue_ramp", 0.0f);
        blueConst = node->GetFloat("Blue_constant", 0.0f);
    }
    // A tint override discards all three ramps and replaces the starting colors with the tint.
    if (node->Has("tint_override")) {
        ValVec3 tint = node->GetVec3Or("tint_override", ValV3(0.0f, 0.0f, 0.0f));
        redRamp = 0.0f;
        redConst = tint.x;
        greenRamp = 0.0f;
        greenConst = tint.y;
        blueRamp = 0.0f;
        blueConst = tint.z;
    }
    animRamp = node->GetFloat("Animation_ramp", 0.0f);
    frames = node->GetInt("#Frames", 1);
    randomFrame = node->GetBool("Random_initial_frame", 0);
}

// Empties a particle system list at reset by clearing its count without deleting the systems.
void ClearPartSysList(SysList* systems) { systems->count = 0; }

// Discards a particle system list's entries at shutdown by setting its count to zero.
void ClearSysList(SysList* systems) { systems->count = 0; }

// Appends the particle system pointer at the current count, then increments the list count.
void AddToPartSysList(SysList* systems, PartSys* sys) {
    systems->items[systems->count] = sys;
    systems->count++;
}

// Clears the system's entry in the list and returns 1; not finding it is fatal.
int RemoveParticleSystem(SysList* systems, PartSys* sys) {
    for (int i = 0; i < systems->count; i++) {
        if (systems->items[i] == sys) {
            systems->items[i] = 0;
            return 1;
        }
    }
    GamePanic("particle: could not find system %x in bucket", sys);
    return 0;
}

// Resets the number of searchable particle types without clearing the entry storage.
void TypeTable::ResetCount(void) { count = 0; }

// Clears the particle type count at shutdown without releasing individual systems.
void TypeTable::Clear(void) { count = 0; }

// Finds the type by its name (the first 15 characters, case ignored) and gives its index; returns whether it found
// one.
int TypeTable::FindByName(const char* name, s32* idx) {
    for (int i = 0; i < count; i++) {
        if (strncasecmp(name, e[i].name, 15) == 0) {
            *idx = i;
            return 1;
        }
    }
    return 0;
}

// Adds an entry for the system with one reference.
void TypeTable::Add(PartSys* sys, const char* name) {
    strncpy(e[count].name, name, 16);
    e[count].name[15] = 0;
    e[count].sys = sys;
    e[count].refs = 1;
    count++;
}

// Drops one reference of the system's entry and returns whether none are left; not finding it is fatal.
int TypeTable::Release(PartSys* sys) {
    for (int i = 0; i < count; i++) {
        if (e[i].sys == sys) {
            return --e[i].refs == 0;
        }
    }
    GamePanic("particle: could not find system %x in bucket", sys);
    return 0;
}

// The type table dump (dead in the shipped build; only its strings remain).
static void DumpTypeTable(const char* name, const TypeTable* types) {
    DebugPrint("%s: %d systems", name, types->count);
    for (int i = 0; i < types->count; i++) {
        DebugPrint("\t%2d: %d, %d", i, types->e[i].refs, types->e[i].sys);
    }
}

// Puts each system into the bucket of its priority (priority - 1).
void BucketPartSystems(SysList* buckets, SysList* systems) {
    for (int i = 0; i < systems->count; i++) {
        AddToPartSysList(&buckets[systems->items[i]->priority - 1], systems->items[i]);
    }
}

// The texture of the first system in first_bucket, other than tex, that a system in second_bucket also uses; -2 when
// there is none.
s32 FindSharedParticleTexture(SysList* first_bucket, SysList* second_bucket, s32 tex) {
    int n;
    int found;
    int j;
    int i;
    s32 texture;
    PartSys **system_cursor;
    for (i = 0; i < first_bucket->count; i++) {
        texture = first_bucket->items[i]->tex;
        if (texture != tex) {
            found = 0;
            n = second_bucket->count;
            system_cursor = second_bucket->items;
            for (j = 0; !found && j < n; j++) {
                found = texture == (*system_cursor)->Tex();
                system_cursor++;
            }
            if (found) {
                return texture;
            }
        }
    }
    return -2;
}

// SortPartSysByPriority checks only the next nonempty bucket for a shared texture.
// It skips the previous texture.
s32 FindNextBucketTexture(SysList* buckets, int bucket_index, s32 tex) {
    for (int k = bucket_index + 1; k < 9; k++) {
        if (buckets[k].count > 0) {
            return FindSharedParticleTexture(&buckets[bucket_index], &buckets[k], tex);
        }
    }
    return -2;
}

// Tests the particle systems in order and stops at the first matching texture.
static inline bool ContainsTexture(PartSys* const* items, int n, s32 tex) {
    bool found = false;
    for (int k = 0; !found && k < n; ++k) {
        found = items[k]->Tex() == tex;
    }
    return found;
}

// Reorders the bucket by texture: systems using texture first go to the front and those using texture last to the back
// (each when not -2), the rest grouped by texture in the order each texture first appears. SortPartSysByPriority
// passes the texture this bucket shares with the previous one and one it shares with the next.
void SortPartSysByTexture(SysList* systems, s32 first, s32 last) {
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
        for (i = 0; i < systems->count; i++) {
            p = systems->items[i];
            if (p->tex == first) {
                *o++ = p;
                nFirst++;
            }
        }
    }
    if (last != -2) {
        for (int j = 0; j < systems->count; j++) {
            const s32 tex = systems->items[j]->Tex();
            if (tex == last) {
                out[systems->count - nLast - 1] = systems->items[j];
                nLast++;
            }
        }
    }
    PartSys* s;
    for (int j = 0; j < systems->count; j++) {
        s = systems->items[j];
        t = s->Tex();
        if (t != first && t != last) {
            bool found = ContainsTexture(out + nFirst, nMid, t);
            if (!found) {
                PartSys* peer;
                out[nFirst + nMid] = s;
                nMid++;
                for (int k = j + 1; k < systems->count; ++k) {
                    peer = systems->items[k];
                    if (peer->tex == t) {
                        out[nFirst + nMid] = peer;
                        nMid++;
                    }
                }
            }
        }
    }
    memcpy(systems->items, out, systems->count * sizeof(PartSys*));
}

// Groups systems by texture in nine priority buckets (priority - 1), then copies the buckets back in order.
// Each bucket puts the previous bucket's choice first and picks a different texture shared with the next
// nonempty bucket for last, when available. An empty bucket passes no choice on.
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

// Scales the direction per axis. The emission scale multiplies the random spread on each axis and the kick on y.
void CalcParticleVelocity(ValVec3* out, const ValVec3* dir, const ValVec3* spread, const ValVec3* scale, f32 kick,
                          f32 emission_scale) {
    out->x = dir->x * scale->x + emission_scale * GetRandomFloatInRange(0, -spread->x, spread->x);
    out->y = dir->y * scale->y + emission_scale * GetRandomFloatInRange(0, -spread->y, spread->y);
    out->z = dir->z * scale->z + emission_scale * GetRandomFloatInRange(0, -spread->z, spread->z);
    out->y += emission_scale * kick;
}

// Returns the square root of 1, 4, 16 or 64 for flipbook particle grids
// and calls GamePanic on any other frame count.
int PowerOf4Sqrt(int n) {
    for (int i = 0; i < 4; i++) {
        if (n == 1 << (i * 2)) {
            return 1 << i;
        }
    }
    GamePanic("particle: power_of_4_sqrt failed on %d", n);
    return 0;
}

// Empty hook after creating a system from parameters or by name. Reusing a named system skips it.
void OnPartSysCreated(const char* name, PartSys* s) {}

// Empty shutdown hook called before the particle manager clears its tables.
void OnParticleManagerShutdown(void) {}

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
    void Release(void);

    // f4 and f118 are never set; vf0C and vf10 return them.
    s32 f4;               // offset 0x4
    u8 pad8[0x118 - 0x8];
    s32 f118;             // offset 0x118
    u8 on;                // offset 0x11C: set by Enable, cleared by Disable
};


// Calls the empty release hook when destroying an unused particle editor object.
PartTweak::~PartTweak(void) { Release(); }

// About -sin(a) for a >= 0, from parabola pieces: with x = (a mod 2 pi) - pi, returns 1 - t * t for t = 2x / pi - 1
// when x >= 0, else minus the same for -x (0 at x = 0 and +/- pi, +/- 1 at x = +/- pi / 2).
static inline f32 Wave(f32 a) {
    f32 x = (f32)fmod(a, 2.0f * M_PI) - M_PI;
    if (!(*(u32*)&x & 0x80000000)) {
        f32 t = 2.0f * x / M_PI - 1.0f;
        return 1.0f - t * t;
    }
    f32 y = -x;
    f32 t = 2.0f * y / M_PI - 1.0f;
    return -(1.0f - t * t);
}

// Sets right_axis = c * x + s * y and up_axis = c * y - s * x (x and y: the camera frame's axes), s = Wave(angle) and
// c = Wave(angle + pi / 2): about -sin and -cos of angle for angle >= 0, so a turn by angle plus a half turn.
void RotateParticleAxes(ValVec3* right_axis, ValVec3* up_axis, f32 angle, const ValMatrix* camera_frame) {
    f32 s = Wave(angle);
    f32 c = Wave(M_PI / 2.0f + angle);
    right_axis->x = c * camera_frame->rot.x.x + s * camera_frame->rot.y.x;
    right_axis->y = c * camera_frame->rot.x.y + s * camera_frame->rot.y.y;
    right_axis->z = c * camera_frame->rot.x.z + s * camera_frame->rot.y.z;
    up_axis->x = c * camera_frame->rot.y.x - s * camera_frame->rot.x.x;
    up_axis->y = c * camera_frame->rot.y.y - s * camera_frame->rot.x.y;
    up_axis->z = c * camera_frame->rot.y.z - s * camera_frame->rot.x.z;
}

// Applies the parameters, allocates maxParticles slots, sets capacity and stores the result of LoadTextureByName.
PartSys::PartSys(const PartParams* params, const char* tex) {
    SetParams(params);
    parts = new ("particles") Particle[params->maxParticles];
    cap = params->maxParticles;
    this->tex = LoadTextureByName(tex, 0);
}

// Leaves particle fields for the emission code to fill in.
inline Particle::Particle(void) {}

// Releases the particle texture before deleting the particle array.
PartSys::~PartSys(void) {
    gxForgetTexture(tex);
    delete[] parts;
}

// Empties the particle ring and clears the spawn accumulator.
void PartSys::Reset(void) {
    head = -1;
    tail = 0;
    accum = 0.0f;
}

// Takes 1 off the spawn accumulator once it reaches 1 and adds spewRate. Then moves head past the particles born
// before time - maxLife, going round the ring, and empties it (head -1, tail 0) when none are left.
void PartSys::Update(f32 time) {
    if (accum >= 1.0f - FLT_EPSILON) {
        accum -= 1.0f;
    }
    int i = head;
    accum += spewRate;
    if (i < 0) {
        return;
    }
    f32 cutoff = time - maxLife;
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

// Draws the live particles with the draw function of the system's type (two runs when the ring wraps).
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

// When the system can emit, adds a particle at the position with a velocity worked out from the direction and the
// system's velocity scale, spread and upward kick, and the given alphaScale (no spin).
void PartSys::EmitWithAlpha(const ValVec3* pos, const ValVec3* dir, f32 alphaScale) {
    if (CanEmit()) {
        ValVec3 velocity;
        CalcParticleVelocity(&velocity, dir, &spread, &velScale, upKick, 1.0f);
        Add(pos, &velocity, 0.0f, alphaScale);
    }
}

// After CanEmit succeeds, Add receives scaled spread and kick, zero angular velocity
// and an alpha scale of one. Only type 2 stores angular velocity.
void PartSys::EmitEffect(const ValVec3* pos, const ValVec3* dir, f32 scale) {
    if (CanEmit()) {
        ValVec3 velocity;
        CalcParticleVelocity(&velocity, dir, &spread, &velScale, upKick, scale);
        Add(pos, &velocity, 0.0f, 1.0f);
    }
}

// When the system can emit, adds a particle like EmitWithAlpha (alphaScale 1) with the spin angVel plus a random
// amount within the system's angSpread.
void PartSys::EmitSpinning(const ValVec3* pos, const ValVec3* dir, f32 angVel) {
    if (CanEmit()) {
        ValVec3 velocity;
        CalcParticleVelocity(&velocity, dir, &spread, &velScale, upKick, 1.0f);
        Add(pos, &velocity, angVel + EfxRandomFloat(-angSpread, angSpread), 1.0f);
    }
}

// Copies the PartParams into the system, sets invLife to 1 / maxLife, for type 1 sets grid (PowerOf4Sqrt(frames)) and
// cell (1 / grid), clamps drag to 0..1 and resets the ring (Reset).
void PartSys::SetParams(const PartParams* params) {
    *(PartParams*)this = *params;
    invLife = 1.0f / params->maxLife;
    switch (params->type) {
    case 1:
        grid = PowerOf4Sqrt(frames);
        cell = 1.0f / grid;
        break;
    }
    drag = Clamp(drag, 0.0f, 1.0f);
    Reset();
}

// The particle count check on reload (dead in the shipped build; only its string remains).
static void CheckMaxParticles(s32 have, s32 want) {
    if (have != want) {
        DebugPrint("particle: max_particles mismatch!  ignoring...");
    }
}

// Puts a particle born now (gParticleTime) at tail (slot 0 when empty) with pos, vel and alphaScale: type 0 takes a
// random rot (randomRot), type 1 a random start frame (randomFrame), type 2 a random spin (randomRot) and angVel;
// another type is fatal. Warns once when called while allow_particle_add is off.
void PartSys::Add(const ValVec3* pos, const ValVec3* vel, f32 angVel, f32 alphaScale) {
    if (!allow_particle_add && !gParticleAddWarned) {
        gParticleAddWarned = 1;
        DebugPrint("%s", "particle: added particle outside of ParticlePreUpdate() and ParticlePostUpdate()");
    }
    Particle particle;
    particle.pos = *pos;
    particle.vel = *vel;
    particle.birth = gParticleTime;
    particle.alphaScale = alphaScale;
    switch (type) {
    case 0:
        particle.rot = randomRot ? EfxRandomMod(4) : 0;
        break;
    case 1:
        particle.frame = randomFrame ? EfxRandomMod(frames) : 0;
        break;
    case 2:
        particle.spin = randomRot ? EfxRandomMod(0xFF) : 0;
        particle.angVel = angVel;
        break;
    default:
        GamePanic("particle: invalid type %d", type);
        break;
    }
    if (head < 0) {
        parts[0] = particle;
        head = 0;
        tail = 1;
    } else {
        parts[tail] = particle;
        tail = (tail + 1) % cap;
    }
}

// The particle editor hook. The game never calls it, so the linker strips it; what remains is its warning string,
// TweakBase's table, and PartTweak's vtable and methods. Only CreateEditInterface itself is gone.
// Do not remove the construction: without it the table is missing from the linked game.
TweakBase* CreateEditInterface(int editMode) {
    if (!editMode) {
        DebugPrint("particle: tried to create editing interface in non-edit mode");
        return 0;
    }
    return new ("partman") PartTweak;
}

// Writes the particle's position at age to out: pos + age * v, with v = vel * damp less kGravity * gravity * fall in y;
// damp is a polynomial in drag and a = age * invLife, and fall is 0.5 * age times another such polynomial.
void PartSys::Integrate(ValVec3* out, const Particle* particle, f32 age) {
    f32 damp;
    f32 a;
    a = age * invLife;
    damp = 1.0f + (a * 0.33f - 1.0f) * (drag * a);
    f32 fall;
    ValVec3 v;
    fall = 0.5f * age * (1.0f + (1.5f * drag * a) * (a * 0.33f - 8.0f / 9.0f));
    ScaleVector(&v, particle->vel, damp);
    v.y -= kGravity * gravity * fall;
    AddScaledVec3(out, particle->pos, v, age);
}


// Truncates a floating color component to an integer and clamps the result to 0 through 255.
static inline int Byte(f32 x) {
    int v = (int)x;
    v = MaxI(v, 0);
    return MinI(v, 0xFF);
}



// Draws n particles as camera-facing quads in batches of eight, each moved by Integrate for its age and sized by the
// size terms; the colour and alpha ramps run over age / maxLife, alpha is scaled by the particle's alphaScale and
// faded toward nearAlpha near the camera, and rot turns the texture by quarter turns.
void PartSys::DrawSprites(Particle* particle, int n) {
    f32 t0;
    ValMatrix* cam;
    f32 age;
    ValMatrix m;
    f32 size;
    cam = GetCameraMatrix();
    int i;
    t0 = gParticleTime;
    ValVec3 d1;
    ValVec3 d2;
    SubtractVec3(&d1, cam->rot.y, cam->rot.x);
    AddVec3(&d2, cam->rot.y, cam->rot.x);
    QuadBatch batch;
    for (i = 0; i < n; particle++, i++) {
        f32 t;
        age = t0 - particle->birth;
        t = age * invLife;
        size = 0.5f * (sizeConst + sizeRamp * age + 0.5f * sizeAccel * Sq(age));
        ValVec3 pos;
        Integrate(&pos, particle, age);
        f32 fade;
        m = *GetCameraMatrix();
        ValVec3 d;
        u32 color;
        SubtractVec3(&d, m.pos, pos);
        f32 ratio = GetVec3SquaredLength(d) / (1.0f + farDist * farDist);
        fade = Clamp(nearAlpha + ratio * (1.0f - nearAlpha), 0.0f, 1.0f);
        color = ARGB(Byte(particle->alphaScale * (fade * (255.0f * (alphaConst + alphaRamp * t)))),
                     Byte(255.0f * (redConst + redRamp * t)),
                     Byte(255.0f * (greenConst + greenRamp * t)),
                     Byte(255.0f * (blueConst + blueRamp * t)));
        int rot = particle->rot;
        int turn[2] = {(rot >> 1) & 1, ((rot + 1) & 2) >> 1};
        TVtx q[4];
        AddScaledVec3(&q[0].pos, pos, d1, size);
        AddScaledVec3(&q[1].pos, pos, d2, size);
        AddScaledVec3(&q[2].pos, pos, d1, -size);
        AddScaledVec3(&q[3].pos, pos, d2, -size);
        q[0].color = q[1].color = q[2].color = q[3].color = color;
        q[0].u = q[1].v = turn[1];
        q[0].v = q[3].u = turn[0];
        q[1].u = q[2].v = 1 - turn[0];
        q[2].u = q[3].v = 1 - turn[1];
        batch.Add(q);
    }
    batch.Flush();
}

// Draws n particles like DrawSprites (camera-facing quads in batches of eight, moved, sized, coloured and faded the
// same way), each showing one cell of the grid x grid flipbook: its start frame plus age / maxLife * frames * animRamp,
// wrapping at frames.
void PartSys::DrawAnimated(Particle* particle, int n) {
    ValMatrix* cam = GetCameraMatrix();
    f32 t0 = gParticleTime;
    ValVec3 d1;
    ValVec3 d2;
    d1.x = cam->rot.y.x - cam->rot.x.x;
    d1.y = cam->rot.y.y - cam->rot.x.y;
    d1.z = cam->rot.y.z - cam->rot.x.z;
    d2.x = cam->rot.y.x + cam->rot.x.x;
    d2.y = cam->rot.y.y + cam->rot.x.y;
    d2.z = cam->rot.y.z + cam->rot.x.z;
    QuadBatch batch;
    for (int i = 0; i < n; particle++, i++) {
        f32 age = t0 - particle->birth;
        f32 t = age * invLife;
        f32 size = 0.5f * (sizeConst + sizeRamp * age + 0.5f * sizeAccel * Sq(age));
        int frame = (particle->frame + (int)(t * (frames * animRamp))) % frames;
        ValVec3 pos;
        Integrate(&pos, particle, age);
        ValMatrix m = *GetCameraMatrix();
        ValVec3 d;
        SubtractVec3(&d, m.pos, pos);
        f32 ratio = GetVec3SquaredLength(d) / (1.0f + farDist * farDist);
        f32 fade = Clamp(nearAlpha + ratio * (1.0f - nearAlpha), 0.0f, 1.0f);
        u32 color = ARGB(Byte(particle->alphaScale * (fade * (255.0f * (alphaConst + alphaRamp * t)))),
                         Byte(255.0f * (redConst + redRamp * t)),
                         Byte(255.0f * (greenConst + greenRamp * t)),
                         Byte(255.0f * (blueConst + blueRamp * t)));
        TVtx q[4];
        AddScaledVec3(&q[0].pos, pos, d1, size);
        AddScaledVec3(&q[1].pos, pos, d2, size);
        AddScaledVec3(&q[2].pos, pos, d1, -size);
        AddScaledVec3(&q[3].pos, pos, d2, -size);
        q[0].color = q[1].color = q[2].color = q[3].color = color;
        q[0].u = q[3].u = CellOf(frame % grid);
        q[1].u = q[2].u = CellOf(frame % grid + 1);
        q[0].v = q[1].v = CellOf(frame / grid);
        q[2].v = q[3].v = CellOf(frame / grid + 1);
        batch.Add(q);
    }
    batch.Flush();
}


// Computes the particle light fraction as one minus shade plus shade times the scaled Y offset from the origin.
static inline f32 ParticleLightFraction(const ValVec3& v, const ValVec3& origin, f32 inv, f32 shade) {
    return 1.0f - shade * (1.0f - inv * (v.y - origin.y));
}

// Draws n particles as quads in the camera plane, turned by spin / 256 of a turn plus angVel * age times the angle ramp
// (angConst, angRamp); moved, sized (at least 0.001) and faded like DrawSprites. Each corner's colour is lit by its
// height relative to the particle's centre, scaled by shading.
void PartSys::DrawRotating(Particle* particle, int n) {
    f32 size;
    ValMatrix* cam = GetCameraMatrix();
    f32 now = gParticleTime;
    f32 shade = 0.5f * shading;
    QuadBatch batch;
    for (int i = 0; i < n; particle++, i++) {
        f32 age = now - particle->birth;
        f32 t = age * invLife;
        f32 inv;
        size = 0.5f * (sizeConst + sizeRamp * age + 0.5f * sizeAccel * Sq(age));
        size = MaxF(size, 0.001f);
        inv = 1.0f / (1.414f * size);
        f32 ang = 2.0f * M_PI * particle->spin / 256.0f + particle->angVel * age * (angConst + angRamp * t);
        ang = (f32)fmod(ang, 2.0f * M_PI);
        ang = 2.0f * M_PI + ang;
        ValVec3 pos;
        Integrate(&pos, particle, age);
        ValVec3 a;
        ValVec3 b;
        RotateParticleAxes(&a, &b, ang, cam);
        ValMatrix m = *GetCameraMatrix();
        ValVec3 d;
        SubtractVec3(&d, m.pos, pos);
        f32 ratio = GetVec3SquaredLength(d) / (1.0f + farDist * farDist);
        f32 fade = Clamp(nearAlpha + ratio * (1.0f - nearAlpha), 0.0f, 1.0f);
        TVtx q[4];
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
        TVtx* v = q;
        for (int k = 0; k < 4; k++, v++) {
            f32 lit = 255.0f * ParticleLightFraction(v->pos, pos, inv, shade);
            u8 al = ClampByte((int)(particle->alphaScale * (fade * (255.0f * (alphaConst + alphaRamp * t)))));
            u8 r = Byte(lit * (redConst + redRamp * t));
            u8 g = Byte(lit * (greenConst + greenRamp * t));
            u8 bl = Byte(lit * (blueConst + blueRamp * t));
            v->color = ARGB(al, r, g, bl);
        }
        batch.Add(q);
    }
    batch.Flush();
}

// Empty destructor for the uninstantiated PartTweak2 class.
PartTweak2::~PartTweak2(void) {}

// Returns zero for the unused particle editor's vf14 slot.
int PartTweak::vf14(void) { return 0; }

// Empty release hook for the unused particle editor.
void PartTweak::Release(void) {}

// Empty base implementation of the unused particle editor's vf18 hook.
void TweakBase::vf18(void) {}

// Empty base implementation of the unused particle editor's vf1C hook.
void TweakBase::vf1C(void) {}

// Returns the unused particle editor's signed field at offset 0x04.
s32 PartTweak::vf0C(void) { return f4; }

// Returns the unused particle editor's signed field at offset 0x118.
s32 PartTweak::vf10(void) { return f118; }

// Forwards the unused particle editor's vf18 hook to the empty base implementation.
void PartTweak::vf18(void) { TweakBase::vf18(); }

// Forwards the unused particle editor's vf1C hook to the empty base implementation.
void PartTweak::vf1C(void) { TweakBase::vf1C(); }

// Sets the unused particle editor's enabled byte to one.
void PartTweak::Enable(void) { on = 1; }

// Clears the unused particle editor's enabled byte.
void PartTweak::Disable(void) { on = 0; }

// Returns the unused particle editor's enabled byte.
u8 PartTweak::IsEnabled(void) { return on; }
