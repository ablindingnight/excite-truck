// Track effects such as smoke can come from fixed spots, follow moving objects or burst at a
// position sent by the race. Each effect definition can supply particles, solid debris or both.
// The track's partemit.val places emitters and groups them by name. A group request fires each
// matching placement once. Placements marked always_on also fire on updates while physics runs.
// An attached emitter moves from its previous position to the object. It adds that displacement
// times one physics tick to its configured velocity. The first move starts at the track placement.
// A direct burst instead uses the position and velocity in the request. It follows the definition's
// repeat count, moving the starting point by the specified step after each burst.
// Speed can change the count and spread. Each piece starts with separately scaled horizontal and
// vertical speeds plus random variation. Debris can get an extra upward push.
// Only placed emitters can tint the screen. For example, smoke in China adds the most opacity
// at its centre and fades with squared camera distance out to 60 metres. Overlapping tints add
// opacity up to full strength and the last one in range supplies the color.
// With two views the game discards both tints. With one it draws any nontransparent tint, then clears it.
// A race reset clears the current views' tints and resets the debris systems without reloading placements.
// Talks to: efxman, trkefx, partman, chunks, event, actseq, pathman, world, terchunk.
#include "game/chunks.h"
#include "game/partman.h"
#include "game/event.h"
#include "game/mem.h"
#include "game/partsys.h"
#include "game/partparams.h"
#include <string.h>
#include "game/collvol.h"
#include "game/common.h"
#include "game/trkefx.h"

struct PartSys;
#include "game/efxman.h"
#include "game/physics.h"
#include "game/ground.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/plainvec.h"
#include "game/rvec.h"
#include "game/partemit.h"
#include <revolution/MTX/vec.h>
#include <stdlib.h>
#include "game/strcopy.h"
#include "game/mathutil.h"
#include "game/vec3_inl.h"
#include "game/round.h"



struct ParticleRef {
    // Set when the definition has this block ("sys_name" and "rotating").
    u8 enabled;  // offset 0x0
    PartSys* sys; // offset 0x4
    u8 rotating; // offset 0x8
};

struct ChunkRef {
    u8 enabled;    // offset 0x0
    Chunks* sys;   // offset 0x4
    // Added to the upward velocity of the spawned chunks.
    f32 upwards;   // offset 0x8
};

// An emitter definition (0x78).
struct EmitterDef {
    s32 id;            // offset 0x0
    // k = speedScale * spawn speed; "speed_scale".
    f32 speedScale;    // offset 0x4
    // Particle count is spew_k + spew_m * k.
    f32 spewK;         // offset 0x8
    f32 spewM;         // offset 0xC
    // params.pt is pt_k + pt_m * k.
    ValPoint ptK;      // offset 0x10
    ValPoint ptM;      // offset 0x18
    // v_k + v_m * k: velocity spread; in this and pt, x is used for x and z.
    ValPoint vK;       // offset 0x20
    ValPoint vM;       // offset 0x28
    // Added to the spawn position.
    RVec3 offset;       // offset 0x30
    // "v_scale": x scales the spawn velocity's x and z, y its y.
    ValPoint vScale;   // offset 0x3C
    // Placed emitters only: screen tint, fog_density (0..1) of fogColor at the middle, none past radius.
    f32 radius;        // offset 0x44
    f32 fogDensity;    // offset 0x48
    u32 fogColor;      // offset 0x4C
    // Event spawns only: spawn this many times, moving by dpos each time; placed emitters spawn once.
    s32 repeat;        // offset 0x50
    RVec3 dpos;         // offset 0x54
    ParticleRef part;  // offset 0x60
    ChunkRef chunk;    // offset 0x6C
};

struct EmitterName {
    char name[32];  // offset 0x0
    s32 id;         // offset 0x20
};

// A placed emitter (0x34).
struct EmitterInst {
    // Effect id from its "name"; events and attaching pick emitters by it.
    s32 fx;          // offset 0x0
    RVec3 pos;        // offset 0x4
    // v, plus its object's movement this frame times kFrameTime.
    RVec3 vel;        // offset 0x10
    RVec3 v;          // offset 0x1C: the "v" key, the emitter's own velocity
    // The track effect's id, looked up from "sys_name".
    s32 emitter;     // offset 0x28
    // Ground hint passed to and back from each spawn.
    s16 slot;        // offset 0x2C
    // "always_on": fires on every unpaused update.
    u8 alwaysOn;     // offset 0x2E
    CollVolume* obj;        // offset 0x30: the physics object it moves with
};

// Spawn parameters for one firing.
struct SpawnParams {
    s32 count;      // offset 0x0
    RVec3 pos;       // offset 0x4
    RVec3 vel;       // offset 0x10
    // Random spread of position and velocity: x is used for x and z, y for y.
    ValPoint pt;    // offset 0x1C
    ValPoint v;     // offset 0x24
};

#include "game/simplearray.h"
#include "game/terchunk.h"
#include "game/physmsg.h"



extern "C" {
void* search_sorted_array(const void* key, const void* base, u32 count, u32 size,
                          int (*compare)(const void*, const void*));  // bsearch
}

s32 gEmitterNameCount;  // effect names
s32 gEmitterDefCount;  // emitter definitions
u32* gFullScreenTints; // per-view fog overlay colour
s32 gParticleAddWarningCount;

EmitterDef gEmitterDefs[64];
EmitterName gTrackEmitterNames[64];
EmitterName gEmitterNames[256];
FixedSimpleArray<EmitterInst, 256> gEmitterInsts;

void ProcessTrackEffects(void);
void SortEmitterDefinitions(void);
void LoadParticleEmitters(void);
void ClearEmitterInsts(void);
void ReleaseEmitterDefSystems(void);
void ResetEmitterSystems(void);
int HandleEmitterSpawnEvent(const void* ev);
int HandleEmitterFxEvent(const void* ev);
void FireEmitterInst(EmitterInst* instance);
s32 FindTrackEffectId(const char* name);

// Clears the emitter definition and name tables, loads the track definitions and the placed emitters, and installs the
// handlers for event types 10 and 11; allocates gFullScreenTints ("fsrecttab"), one entry per player of the world.
void InitializeParticleEffects(void) {
    gEmitterDefCount = 0;
    gEmitterNameCount = 0;
    memset(gEmitterNames, 0, sizeof(gEmitterNames));
    memset(gTrackEmitterNames, 0, sizeof(gTrackEmitterNames));
    ProcessTrackEffects();
    SortEmitterDefinitions();
    LoadParticleEmitters();
    RegisterEventHandler(HandleEmitterSpawnEvent, kPhysMsgEmitterSpawn);
    RegisterEventHandler(HandleEmitterFxEvent, kPhysMsgEmitterFx);
    gFullScreenTints = new ("fsrecttab") u32[GetWorldNumPlayers()];
}

// Frees gFullScreenTints, uninstalls the two event handlers, clears the placed emitter instances and releases the
// particle and chunk systems of the emitter definitions.
void CleanupParticleEffects(void) {
    if (gFullScreenTints) {
        delete[] gFullScreenTints;
    }
    gFullScreenTints = 0;
    EventUnInstallHandler(HandleEmitterFxEvent);
    EventUnInstallHandler(HandleEmitterSpawnEvent);
    ClearEmitterInsts();
    ReleaseEmitterDefSystems();
}

// Resets the emitter chunk systems, then clears the full-screen tint for each current view.
void ResetEmittersAndTints(void) {
    ResetEmitterSystems();
    for (int i = 0; i < GetViewCount(); i++) {
        gFullScreenTints[i] = 0;
    }
}

// Move attached emitters with their objects even during a pause. Add the position change multiplied by
// the tick length to their configured velocity. Only fire the automatic emitters when physics is running.
void UpdateParticleEmitters(void) {
    if (allow_particle_add != 1) {
        if (gParticleAddWarningCount == 0) {
            DebugPrint("allow_particle_add is false!!");
        }
        gParticleAddWarningCount = (gParticleAddWarningCount + 1) % 5;
    }
    for (int i = 0; i < gEmitterInsts.count; i++) {
        // Move each emitter instance with its object and derive its velocity.
        EmitterInst* in = &gEmitterInsts[i];
        CollVolume* o = in->obj;
        if (o) {
            in->vel.x = o->mtx.pos.x - in->pos.x;
            in->vel.y = o->mtx.pos.y - in->pos.y;
            in->vel.z = o->mtx.pos.z - in->pos.z;
            ScaleVector(&in->vel, in->vel, kFrameTime);
            in->vel += in->v;
            in->pos.x = o->mtx.pos.x;
            in->pos.y = o->mtx.pos.y;
            in->pos.z = o->mtx.pos.z;
        } else {
            in->vel.x = in->v.x;
            in->vel.y = in->v.y;
            in->vel.z = in->v.z;
        }
        if (in->alwaysOn && !IsPhysicsPaused()) {
            FireEmitterInst(in);
        }
    }
}

// Draw a nontransparent tint if there is one view, then clear each current view's tint either way.
// Runs but does nothing: the scrolling terrain chunk pass called first has no chunks to draw.
void DrawScreenTints(void) {
    DrawVisibleTerChunks();
    for (int i = 0; i < GetViewCount(); i++) {
        if (GetViewCount() == 1) {
            Begin2DUntexturedDraw();
            if (gFullScreenTints[i] >> 24) {
                s32 x, y, w, h;
                GetViewRect(&x, &y, &w, &h, i);
                DrawFilledRect(x, y, w, h, gFullScreenTints[i]);
            }
            End2DDraw();
        }
        gFullScreenTints[i] = 0;
    }
}

// Searches as many names as there are placed emitters, not gEmitterNameCount, without case; ReadEmitterInstance
// matches names with case.
s32 FindEmbeddedEffectId(const char* name) {
    for (int i = 0; i < gEmitterInsts.count; i++) {
        if (strcasecmp(gEmitterNames[i].name, name) == 0) {
            return gEmitterNames[i].id;
        }
    }
    return -1;
}

// Attaches the emitters of an effect ("$name" or "name") to a moving object.
void AttachEffectEmitter(const char* name, CollVolume* obj) {
    char buf[32];
    if (*name == '$') {
        name++;
    }
    SafeStrCopy(buf, name, 32);
    s32 fx = FindEmbeddedEffectId(buf);
    for (int i = 0; i < gEmitterInsts.count; i++) {
        EmitterInst& e = gEmitterInsts[i];
        if (e.fx == fx) {
            e.obj = obj;
        }
    }
}

// The particle and chunk loaders enable a reference only when its node exists.
int SetNodePresentFlag(u8* flag, void* node) {
    if (node) {
        *flag = 1;
    } else {
        *flag = 0;
    }
    return *flag;
}

// ParseTrackEffectDefinition loads the particle system and rotation flag here.
// A missing node disables the reference and clears the system pointer.
void LoadParticleRef(ParticleRef* particle_ref, ValueNode* node) {
    if (SetNodePresentFlag(&particle_ref->enabled, node)) {
        particle_ref->sys = LoadParticleSystem(node->GetValue("sys_name"));
        particle_ref->rotating = node->GetBool("rotating", 0);
    } else {
        particle_ref->sys = 0;
    }
}

// ParseTrackEffectDefinition reads the chunk system and upward speed here.
// A missing node disables the reference and clears the system pointer.
void ParseEmitterChunk(ChunkRef* chunk_ref, ValueNode* node) {
    if (SetNodePresentFlag(&chunk_ref->enabled, node)) {
        chunk_ref->sys = GetOrCreateChunkSystem(node->GetValue("sys_name"));
        chunk_ref->upwards = node->GetFloat("upwards", 0.0f);
    } else {
        chunk_ref->sys = 0;
    }
}

// Packs the three color components multiplied by 255 as red, green and blue with alpha 255.
static inline u32 PackEmitterColor(const ValVec3& color) {
    return ARGB(0xFF, 255.0f * color.x, 255.0f * color.y, 255.0f * color.z);
}

// Adds the next emitter definition from a "trkeffect_<name>" node: its id (kept with <name> in gTrackEmitterNames),
// the spew, point, velocity, offset, radius, fog and repeat values (defaults when missing), and the "particle" system
// and "chunk" spawner when those children exist.
void ParseTrackEffectDefinition(ValueNode* node) {
    ValV3 zero3(0.0f, 0.0f, 0.0f);
    ValPoint zero2;
    zero2.x = 0.0f;
    zero2.y = 0.0f;
    EmitterDef* d = &gEmitterDefs[gEmitterDefCount];
    d->id = node->GetIntValue("id");
    const char* name = node->GetName();
    name += strlen("trkeffect");
    if (*name == '_') {
        name++;
    }
    gTrackEmitterNames[gEmitterDefCount].id = d->id;
    SafeStrCopy(gTrackEmitterNames[gEmitterDefCount].name, name, 32);
    d->speedScale = node->GetFloat("speed_scale", 0.0f);
    d->spewK = node->GetFloat("spew_k", 0.0f);
    d->spewM = node->GetFloat("spew_m", 0.0f);
    d->ptK = node->GetPointOr("pt_k", zero2);
    d->ptM = node->GetPointOr("pt_m", zero2);
    d->vK = node->GetPointOr("v_k", zero2);
    d->vM = node->GetPointOr("v_m", zero2);
    d->offset = node->GetVec3Or("offset", zero3);
    d->vScale = node->GetPointOr("v_scale", zero2);
    d->radius = node->GetFloat("radius", 0.001f);
    d->fogDensity = node->GetFloat("fog_density", 0.0f);
    ValVec3 fog = ValVec3(node->GetVec3Or("fog_color", ValV3(1.0f, 1.0f, 1.0f)));
    d->fogColor = PackEmitterColor(fog);
    d->repeat = node->GetInt("repeat", 1);
    d->dpos = node->GetVec3Or("dpos", zero3);
    LoadParticleRef(&d->part, node->FindChild("particle"));
    ParseEmitterChunk(&d->chunk, node->FindChild("chunk"));
    gEmitterDefCount++;
}

// Reads one placed "emitter".
void ReadEmitterInstance(ValueNode* node) {
    s32 fx = gEmitterNameCount;
    EmitterInst* in = gEmitterInsts.Add();
    for (int i = 0; i < gEmitterNameCount; i++) {
        if (strcmp(gEmitterNames[i].name, node->GetValue("name")) == 0) {
            fx = gEmitterNames[i].id;
        }
    }
    in->fx = fx;
    in->alwaysOn = node->GetBool("always_on", 0);
    in->emitter = FindTrackEffectId(node->GetValue("sys_name"));
    const ValVec3& pt = node->GetVec3("pt");
    in->pos.x = pt.x;
    in->pos.y = pt.y;
    in->pos.z = pt.z;
    const ValVec3& v = node->GetVec3("v");
    in->v.x = v.x;
    in->v.y = v.y;
    in->v.z = v.z;
    in->obj = 0;
    in->vel.x = in->v.x;
    in->vel.y = in->v.y;
    in->vel.z = in->v.z;
    ResetGroundHint(&in->slot);
    if (fx == gEmitterNameCount) {
        gEmitterNames[gEmitterNameCount].id = fx;
        SafeStrCopy(gEmitterNames[gEmitterNameCount].name, node->GetValue("name"), 32);
        gEmitterNameCount++;
    }
}

// Empties gEmitterInsts, then reads "partemit.val" (if it loads) and calls ReadEmitterInstance for each child named
// "emitter" (compared without case).
void LoadParticleEmitters(void) {
    gEmitterInsts.count = 0;
    ValueTable* table = TryLoadValueTable("partemit.val");
    if (table) {
        int i = 0;
        ValueNode* node = table->GetChild(i++);
        while (node) {
            if (strcasecmp(node->GetName(), "emitter") == 0) {
                ReadEmitterInstance(node);
            }
            node = table->GetChild(i++);
        }
        FreeValueTable(table);
    }
}

// Resets the emitter instance count during particle effect cleanup.
void ClearEmitterInsts(void) { gEmitterInsts.count = 0; }

// Subtracts the second signed emitter ID from the first for sorting and lookup.
int CompareIntegers(const void* a, const void* b) { return *(const s32*)a - *(const s32*)b; }

// Sorts the populated emitter definitions by increasing ID for later searches.
void SortEmitterDefinitions(void) { qsort(gEmitterDefs, gEmitterDefCount, sizeof(EmitterDef), CompareIntegers); }

// Returns null for a nonpositive ID. Otherwise searches the sorted emitter definitions for that ID.
EmitterDef* GetEmitterDefinition(s32 id) {
    if (id <= 0) {
        return 0;
    }
    return (EmitterDef*)search_sorted_array(&id, gEmitterDefs, gEmitterDefCount, sizeof(EmitterDef), CompareIntegers);
}

// ReadEmitterInstance gets the first ID matching the name regardless of case, or -1.
s32 FindTrackEffectId(const char* name) {
    for (int i = 0; i < gEmitterDefCount; i++) {
        if (strcasecmp(gTrackEmitterNames[i].name, name) == 0) {
            return gTrackEmitterNames[i].id;
        }
    }
    return -1;
}

// For each track effect table (GetTrackEffectTable(0, 1, ...)), parses every child whose name starts with "trkeffect"
// as an emitter definition.
void ProcessTrackEffects(void) {
    ValueTable* table;
    for (int i = 0; (table = GetTrackEffectTable(i)) != 0; i++) {
        for (int j = 0; table->GetChild(j); j++) {
            ValueNode* node = table->GetChild(j);
            if (strncmp(node->GetName(), "trkeffect", 9) == 0) {
                ParseTrackEffectDefinition(node);
            }
        }
    }
}

// For each of the gEmitterDefCount emitter definitions, releases its particle system and its chunk system when set.
void ReleaseEmitterDefSystems(void) {
    EmitterDef* d = gEmitterDefs;
    for (int i = 0; i < gEmitterDefCount; d++, i++) {
        if (d->part.sys) {
            ProcessPartSystemRelease(d->part.sys);
        }
        if (d->chunk.sys) {
            ReleaseChunkSystem(d->chunk.sys);
        }
    }
}

// ResetEmittersAndTints resets each emitter's chunk system if present.
void ResetEmitterSystems(void) {
    EmitterDef* d = gEmitterDefs;
    for (int i = 0; i < gEmitterDefCount; d++, i++) {
        if (d->chunk.sys) {
            d->chunk.sys->Reset();
        }
    }
}


// Fills params: with k = min(1, speedScale * the spawn's speed), count = spewK + spewM * k, pos = spawn pos + offset,
// vel = spawn vel scaled by vScale (x and z by vScale.x, y by vScale.y), spreads pt and v = ptK + ptM * k, vK + vM * k.
void CalculateSpawnParameters(SpawnParams* params, const EmitterDef* emitter, const Spawn* spawn) {
    f32 k = emitter->speedScale * PSVECMag(&spawn->vel);
    k = MinF(1.0f, k);
    params->count = emitter->spewK + emitter->spewM * k;
    AddVec3(&params->pos, spawn->pos, emitter->offset);
    params->vel.Set(spawn->vel.x * emitter->vScale.x, spawn->vel.y * emitter->vScale.y,
                    spawn->vel.z * emitter->vScale.x);
    params->pt.x = emitter->ptK.x + emitter->ptM.x * k;
    params->pt.y = emitter->ptK.y + emitter->ptM.y * k;
    params->v.x = emitter->vK.x + emitter->vM.x * k;
    params->v.y = emitter->vK.y + emitter->vM.y * k;
}

// Samples a random offset between -r and r for particle or chunk position and velocity.
static inline f32 Rand(f32 r) { return EfxRandomFloat(-r, r); }

// Computes the spawn parameters, then for each of count particles picks a random position and velocity within the
// spreads pt and v and emits it: EmitParticleTrail with angVel 5.0f when part.rotating, else EmitParticles.
void SpawnParticleEffects(const EmitterDef* emitter, const Spawn* spawn) {
    SpawnParams params;
    CalculateSpawnParameters(&params, emitter, spawn);
    for (int i = 0; i < params.count; i++) {
        RVec3 pos(params.pos.x + Rand(params.pt.x), params.pos.y + Rand(params.pt.y), params.pos.z + Rand(params.pt.x));
        RVec3 vel(params.vel.x + Rand(params.v.x), params.vel.y + Rand(params.v.y), params.vel.z + Rand(params.v.x));
        if (emitter->part.rotating) {
            EmitParticleTrail(emitter->part.sys, &pos, &vel, 5.0f);
        } else {
            EmitParticles(emitter->part.sys, &pos, &vel);
        }
    }
}

// Computes the spawn parameters, adds chunk.upwards to the velocity's y, then for each of count chunks picks a random
// position and velocity within the spreads and spawns it from chunk.sys with the spawn's slot and -1.
void SpawnParticleChunks(const EmitterDef* emitter, const Spawn* spawn) {
    SpawnParams params;
    CalculateSpawnParameters(&params, emitter, spawn);
    params.vel.y += emitter->chunk.upwards;
    for (int i = 0; i < params.count; i++) {
        RVec3 pos(params.pos.x + Rand(params.pt.x), params.pos.y + Rand(params.pt.y), params.pos.z + Rand(params.pt.x));
        RVec3 vel(params.vel.x + Rand(params.v.x), params.vel.y + Rand(params.v.y), params.vel.z + Rand(params.v.x));
        emitter->chunk.sys->Spawn(&pos, &vel, spawn->slot, -1);
    }
}

// Adds to each view's tint alpha by its distance to the emitter (fog_density at the centre, nothing at radius) and
// sets the tint's colour to fog_color; DrawScreenTints shows it only when there is one view.
void ApplyEmitterFog(const EmitterDef* emitter, const Spawn* spawn) {
    f32 a;
    for (int i = 0; i < GetViewCount(); i++) {
        ValMatrix v = *GetViewCamera(i);
        RVec3 p;
        RVec3 diff;
        AddVec3(&p, spawn->pos, emitter->offset);
        SubtractVec3(&diff, p, v.pos);
        f32 r2 = Sq(emitter->radius);
        f32 d2 = PSVECDotProduct(&diff, &diff);
        if (d2 < r2) {
            f32 t = d2 / r2;
            if (1.0f < t) {
                t = 1.0f;
            }
            t = MaxF(t, 0.0f);
            a = 255.0f * emitter->fogDensity;
            f32 f = Lerp(a, 0.0f, t);
            int add = Round(f);
            int c = ClampByte(add + (gFullScreenTints[i] >> 24));
            gFullScreenTints[i] = ARGB(c, emitter->fogColor >> 16, emitter->fogColor >> 8, emitter->fogColor);
        }
    }
}

// Handler for event type 10 (payload a Spawn): looks up the emitter definition by the spawn's id and, repeat times,
// spawns its particles and chunks (each when enabled), moving the spawn position by dpos each time. Returns 0x20.
int HandleEmitterSpawnEvent(const void* ev) {
    const Spawn* event = (const Spawn*)ev;
    EmitterDef* d = GetEmitterDefinition(event->id);
    Spawn se = *event;
    if (d) {
        for (int i = 0; i < d->repeat; i++) {
            if (d->part.enabled) {
                SpawnParticleEffects(d, &se);
            }
            if (d->chunk.enabled) {
                SpawnParticleChunks(d, &se);
            }
            AddVec3(&se.pos, se.pos, d->dpos);
        }
    }
    return 0x20;
}

// Handler for event type 11 (payload an s32 effect id): fires every placed emitter whose fx matches it. Returns 4.
int HandleEmitterFxEvent(const void* ev) {
    const s32* effect_id = (const s32*)ev;
    for (int i = 0; i < gEmitterInsts.count; i++) {
        EmitterInst* instance = &gEmitterInsts[i];
        if (instance->fx == *effect_id) {
            FireEmitterInst(instance);
        }
    }
    return 4;
}

// Fire a placed emitter once at its current position and velocity, using its ground hint for debris.
// A known effect can tint the view, emit particles and throw debris. An unknown effect does none of these.
void FireEmitterInst(EmitterInst* instance) {
    Spawn s;
    s.slot = instance->slot;
    s.pos.x = instance->pos.x;
    s.pos.y = instance->pos.y;
    s.pos.z = instance->pos.z;
    s.vel.x = instance->vel.x;
    s.vel.y = instance->vel.y;
    s.vel.z = instance->vel.z;
    s.id = instance->emitter;
    EmitterDef* d = GetEmitterDefinition(s.id);
    if (d) {
        ApplyEmitterFog(d, &s);
        if (d->part.enabled) {
            SpawnParticleEffects(d, &s);
        }
        if (d->chunk.enabled) {
            SpawnParticleChunks(d, &s);
        }
    } else {
        DebugPrint("Hey DUDE!  I can't find an effect with id %d.", s.id);
    }
    instance->slot = s.slot;
}
