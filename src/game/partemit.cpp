// Track particle emitters (0x8029F03C-0x802A0940): "trkeffect_*" emitter definitions from the track
// tables (spew counts, spread points, offsets, particle system and/or chunk spawner, fog fade near the
// camera), the "emitter" instances placed by "partemit.val" (optionally attached to moving objects and
// always on), and the world events that fire them. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/plainvec.h"
#include "game/rvec.h"
#include <revolution/MTX/vec.h>
#include "game/strcopy.h"
#include "game/mathutil.h"

void* operator new[](size_t size, const char* tag);

// PartVec: rvec.h's RVec3.
// What an emitter fires from: position, velocity, a sound/slot handle and the emitter id.
struct Spawn {
    RVec3 pos;   // offset 0x0
    RVec3 vel;   // offset 0xC
    s16 slot;   // offset 0x18
    s32 id;     // offset 0x1C
};

struct SpawnEvent {
    SpawnEvent(void) {}
    s32 w[6];  // offset 0x0
    s16 slot;  // offset 0x18
    s32 id;    // offset 0x1C
};

class Chunks {
public:
    virtual ~Chunks(void);
    virtual void Update(void);                                                   // 0xC
    virtual void vf10(void);
    virtual void vf14(void);
    virtual void Spawn(const RVec3* pos, const RVec3* vel, int slot, int a);      // 0x18
};

struct ParticleRef {
    u8 enabled;  // offset 0x0
    s32 sys;     // offset 0x4
    u8 rotating; // offset 0x8
};

struct ChunkRef {
    u8 enabled;    // offset 0x0
    Chunks* sys;   // offset 0x4
    f32 upwards;   // offset 0x8
};

// An emitter definition (0x78).
struct EmitterDef {
    s32 id;            // offset 0x0
    f32 speedScale;    // offset 0x4
    f32 spewK;         // offset 0x8
    f32 spewM;         // offset 0xC
    ValPoint ptK;      // offset 0x10
    ValPoint ptM;      // offset 0x18
    ValPoint vK;       // offset 0x20
    ValPoint vM;       // offset 0x28
    RVec3 offset;       // offset 0x30
    ValPoint vScale;   // offset 0x3C
    f32 radius;        // offset 0x44
    f32 fogDensity;    // offset 0x48
    u32 fogColor;      // offset 0x4C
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
    s32 fx;          // offset 0x0
    RVec3 pos;        // offset 0x4
    RVec3 vel;        // offset 0x10
    RVec3 v;          // offset 0x1C
    s32 emitter;     // offset 0x28
    s16 slot;        // offset 0x2C
    u8 alwaysOn;     // offset 0x2E
    struct EmitterObj* obj; // offset 0x30
};

struct EmitterObj {
    u8 pad[0x60];
    RVec3 pos;  // offset 0x60
};

// Spawn parameters for one firing.
struct SpawnParams {
    s32 count;      // offset 0x0
    RVec3 pos;       // offset 0x4
    RVec3 vel;       // offset 0x10
    ValPoint pt;    // offset 0x1C
    ValPoint v;     // offset 0x24
};

// ViewState: common.h's PlainValMatrix.
#include "game/tarray.h"

#include "game/tfixed.h"

typedef int (*EventHandler)(const void* e);

extern "C" {
void* memset(void* p, int c, u32 n);
u32 strlen(const char* s);
int strcmp(const char* a, const char* b);
int strcasecmp(const char* a, const char* b);
int strncmp(const char* a, const char* b, u32 n);
void qsort(void* base, u32 n, u32 size, int (*cmp)(const void*, const void*));
void* fn_800241DC(const void* key, const void* base, u32 n, u32 size, int (*cmp)(const void*, const void*));  // bsearch
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
int IsPhysicsPaused(void);
int GetViewCount(void);  // player views
int GetWorldNumPlayers(void);  // max player views
PlainValMatrix* GetViewCamera(int i);
void GetViewRect(s32* x, s32* y, s32* w, s32* h, int i);
void ResetGroundHint(s16* h);
void RegisterEventHandler(EventHandler h, u8 type);
void EventUnInstallHandler(EventHandler h);
void fn_802029FC(void);
f32 EfxRandomFloat(f32 lo, f32 hi);  // random range
s32 LoadParticleSystem(const char* name);
void ProcessPartSystemRelease(s32 sys);
void EmitParticles(s32 sys, const RVec3* pos, const RVec3* vel);
void EmitParticleTrail(s32 sys, const RVec3* pos, const RVec3* vel, f32 a);
Chunks* GetOrCreateChunkSystem(const char* name);
void ReleaseChunkSystem(Chunks* c);
ValueTable* GetTrackEffectTable(int i);
void Begin2DUntexturedDraw(void);
void End2DDraw(void);
void DrawFilledRect(s32 x, s32 y, s32 w, s32 h, u32 color);
void DebugPrint(const char* fmt, ...);
}

extern u8 allow_particle_add;


static inline void ScaleAdd(RVec3* v, f32 k, const RVec3* a) {
    v->x *= k;
    v->y *= k;
    v->z *= k;
    v->x += a->x;
    v->y += a->y;
    v->z += a->z;
}



ModuleTag lbl_8055F810;
s32 gEmitterNameCount;  // effect names
s32 gEmitterDefCount;  // emitter definitions
u32* gFullScreenTints; // per-view fog overlay colour
s32 lbl_8055F824;

EmitterDef gEmitterDefs[64];
EmitterName gTrackEmitterNames[64];
EmitterName gEmitterNames[256];
TFixed<EmitterInst, 256> lbl_804B9B7C;

extern "C" {

void ProcessTrackEffects(void);
void SortEmitterDefinitions(void);
void LoadParticleEmitters(void);
void fn_8029FDDC(void);
void ReleaseEmitterDefSystems(void);
void UpdateEmitterSystems(void);
int HandleEmitterSpawnEvent(const void* e);
int HandleEmitterFxEvent(const void* e);
void FireEmitterInst(EmitterInst* in);
s32 FindParticleIdFromName(const char* name);

void InitializeParticleEffects(void) {
    gEmitterDefCount = 0;
    gEmitterNameCount = 0;
    memset(gEmitterNames, 0, sizeof(gEmitterNames));
    memset(gTrackEmitterNames, 0, sizeof(gTrackEmitterNames));
    ProcessTrackEffects();
    SortEmitterDefinitions();
    LoadParticleEmitters();
    RegisterEventHandler(HandleEmitterSpawnEvent, 10);
    RegisterEventHandler(HandleEmitterFxEvent, 11);
    gFullScreenTints = new ("fsrecttab") u32[GetWorldNumPlayers()];
}

void CleanupParticleEffects(void) {
    if (gFullScreenTints) {
        delete[] gFullScreenTints;
    }
    gFullScreenTints = 0;
    EventUnInstallHandler(HandleEmitterFxEvent);
    EventUnInstallHandler(HandleEmitterSpawnEvent);
    fn_8029FDDC();
    ReleaseEmitterDefSystems();
}

void fn_8029F124(void) {
    UpdateEmitterSystems();
    for (int i = 0; i < GetViewCount(); i++) {
        gFullScreenTints[i] = 0;
    }
}

void UpdateParticleEmitters(void) {
    if (allow_particle_add != 1) {
        if (lbl_8055F824 == 0) {
            DebugPrint("allow_particle_add is false!!");
        }
        lbl_8055F824 = (lbl_8055F824 + 1) % 5;
    }
    for (int i = 0; i < lbl_804B9B7C.n; i++) {
        // Move each emitter instance with its object and derive its velocity.
        EmitterInst* in = &lbl_804B9B7C[i];
        EmitterObj* o = in->obj;
        if (o) {
            in->vel.x = o->pos.x - in->pos.x;
            in->vel.y = o->pos.y - in->pos.y;
            in->vel.z = o->pos.z - in->pos.z;
            ScaleAdd(&in->vel, 0.016683351f, &in->v);
            in->pos.x = o->pos.x;
            in->pos.y = o->pos.y;
            in->pos.z = o->pos.z;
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

void DrawScreenTints(void) {
    fn_802029FC();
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

s32 FindParticleIdByName(const char* name) {
    for (int i = 0; i < lbl_804B9B7C.n; i++) {
        if (strcasecmp(gEmitterNames[i].name, name) == 0) {
            return gEmitterNames[i].id;
        }
    }
    return -1;
}

// Attaches the emitters of an effect ("$name" or "name") to a moving object.
void AttachEffectEmitter(const char* name, EmitterObj* obj) {
    char buf[32];
    if (*name == '$') {
        name++;
    }
    SafeStrCopy(buf, name, 32);
    s32 fx = FindParticleIdByName(buf);
    for (int i = 0; i < lbl_804B9B7C.n; i++) {
        EmitterInst& e = lbl_804B9B7C[i];
        if (e.fx == fx) {
            e.obj = obj;
        }
    }
}

int fn_8029F510(u8* flag, void* node) {
    if (node) {
        *flag = 1;
    } else {
        *flag = 0;
    }
    return *flag;
}

void LoadParticleRef(ParticleRef* p, ValueNode* node) {
    if (fn_8029F510(&p->enabled, node)) {
        p->sys = LoadParticleSystem(node->GetValue("sys_name"));
        p->rotating = node->GetBool("rotating", 0);
    } else {
        p->sys = 0;
    }
}

void ParseParticleSystemParams(ChunkRef* c, ValueNode* node) {
    if (fn_8029F510(&c->enabled, node)) {
        c->sys = GetOrCreateChunkSystem(node->GetValue("sys_name"));
        c->upwards = node->GetFloat("upwards", 0.0f);
    } else {
        c->sys = 0;
    }
}

// Reads one "trkeffect_<name>" emitter definition.
static inline u32 PackEmitterColor(const ValVec3& color) {
    return ARGB(0xFF, 255.0f * color.x, 255.0f * color.y, 255.0f * color.z);
}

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
    *(ValVec3*)&d->offset = node->GetVec3Or("offset", zero3);
    d->vScale = node->GetPointOr("v_scale", zero2);
    d->radius = node->GetFloat("radius", 0.001f);
    d->fogDensity = node->GetFloat("fog_density", 0.0f);
    ValVec3 fog = ValVec3(node->GetVec3Or("fog_color", ValV3(1.0f, 1.0f, 1.0f)));
    d->fogColor = PackEmitterColor(fog);
    d->repeat = node->GetInt("repeat", 1);
    *(ValVec3*)&d->dpos = node->GetVec3Or("dpos", zero3);
    LoadParticleRef(&d->part, node->FindChild("particle"));
    ParseParticleSystemParams(&d->chunk, node->FindChild("chunk"));
    gEmitterDefCount++;
}

// Reads one placed "emitter".
void ReadEmitterInstance(ValueNode* node) {
    s32 fx = gEmitterNameCount;
    EmitterInst* in = lbl_804B9B7C.Add();
    for (int i = 0; i < gEmitterNameCount; i++) {
        if (strcmp(gEmitterNames[i].name, node->GetValue("name")) == 0) {
            fx = gEmitterNames[i].id;
        }
    }
    in->fx = fx;
    in->alwaysOn = node->GetBool("always_on", 0);
    in->emitter = FindParticleIdFromName(node->GetValue("sys_name"));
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

void LoadParticleEmitters(void) {
    lbl_804B9B7C.n = 0;
    ValueTable* t = TryLoadValueTable("partemit.val");
    if (t) {
        int i = 0;
        ValueNode* n = t->GetChild(i++);
        while (n) {
            if (strcasecmp(n->GetName(), "emitter") == 0) {
                ReadEmitterInstance(n);
            }
            n = t->GetChild(i++);
        }
        FreeValueTable(t);
    }
}

void fn_8029FDDC(void) { lbl_804B9B7C.n = 0; }

int CompareIntegers(const void* a, const void* b) { return *(const s32*)a - *(const s32*)b; }

void SortEmitterDefinitions(void) { qsort(gEmitterDefs, gEmitterDefCount, sizeof(EmitterDef), CompareIntegers); }

EmitterDef* GetEmitterDefinition(s32 id) {
    if (id <= 0) {
        return 0;
    }
    return (EmitterDef*)fn_800241DC(&id, gEmitterDefs, gEmitterDefCount, sizeof(EmitterDef), CompareIntegers);
}

s32 FindParticleIdFromName(const char* name) {
    for (int i = 0; i < gEmitterDefCount; i++) {
        if (strcasecmp(gTrackEmitterNames[i].name, name) == 0) {
            return gTrackEmitterNames[i].id;
        }
    }
    return -1;
}

void ProcessTrackEffects(void) {
    ValueTable* t;
    for (int i = 0; (t = GetTrackEffectTable(i)) != 0; i++) {
        for (int j = 0; t->GetChild(j); j++) {
            ValueNode* n = t->GetChild(j);
            if (strncmp(n->GetName(), "trkeffect", 9) == 0) {
                ParseTrackEffectDefinition(n);
            }
        }
    }
}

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

void UpdateEmitterSystems(void) {
    EmitterDef* d = gEmitterDefs;
    for (int i = 0; i < gEmitterDefCount; d++, i++) {
        if (d->chunk.sys) {
            d->chunk.sys->Update();
        }
    }
}


void CalculateSpawnParameters(SpawnParams* p, const EmitterDef* d, const Spawn* s) {
    f32 k = d->speedScale * PSVECMag((const Vec*)&s->vel);
    k = 1.0f < k ? 1.0f : k;
    p->count = d->spewK + d->spewM * k;
    p->pos.x = s->pos.x + d->offset.x;
    p->pos.y = s->pos.y + d->offset.y;
    p->pos.z = s->pos.z + d->offset.z;
    p->vel.Set(s->vel.x * d->vScale.x, s->vel.y * d->vScale.y, s->vel.z * d->vScale.x);
    p->pt.x = d->ptK.x + d->ptM.x * k;
    p->pt.y = d->ptK.y + d->ptM.y * k;
    p->v.x = d->vK.x + d->vM.x * k;
    p->v.y = d->vK.y + d->vM.y * k;
}

static inline f32 Rand(f32 r) { return EfxRandomFloat(-r, r); }

void SpawnParticleEffects(const EmitterDef* d, const Spawn* s) {
    SpawnParams p;
    CalculateSpawnParameters(&p, d, s);
    for (int i = 0; i < p.count; i++) {
        RVec3 pos;
        RVec3 vel;
        f32 z = p.pos.z + Rand(p.pt.x);
        f32 y = p.pos.y + Rand(p.pt.y);
        pos.x = p.pos.x + Rand(p.pt.x);
        pos.y = y;
        pos.z = z;
        z = p.vel.z + Rand(p.v.x);
        y = p.vel.y + Rand(p.v.y);
        vel.x = p.vel.x + Rand(p.v.x);
        vel.y = y;
        vel.z = z;
        if (d->part.rotating) {
            EmitParticleTrail(d->part.sys, &pos, &vel, 5.0f);
        } else {
            EmitParticles(d->part.sys, &pos, &vel);
        }
    }
}

void SpawnParticleChunks(const EmitterDef* d, const Spawn* s) {
    SpawnParams p;
    CalculateSpawnParameters(&p, d, s);
    p.vel.y += d->chunk.upwards;
    for (int i = 0; i < p.count; i++) {
        RVec3 pos;
        RVec3 vel;
        f32 z = p.pos.z + Rand(p.pt.x);
        f32 y = p.pos.y + Rand(p.pt.y);
        pos.x = p.pos.x + Rand(p.pt.x);
        pos.y = y;
        pos.z = z;
        z = p.vel.z + Rand(p.v.x);
        y = p.vel.y + Rand(p.v.y);
        vel.x = p.vel.x + Rand(p.v.x);
        vel.y = y;
        vel.z = z;
        d->chunk.sys->Spawn(&pos, &vel, s->slot, -1);
    }
}

// Fogs each player view by its distance to the emitter.

void ApplyEmitterFog(const EmitterDef* d, const Spawn* s) {
    f32 a;
    for (int i = 0; i < GetViewCount(); i++) {
        PlainValMatrix v = *GetViewCamera(i);
        RVec3 p;
        RVec3 diff;
        p.x = s->pos.x + d->offset.x;
        p.y = s->pos.y + d->offset.y;
        p.z = s->pos.z + d->offset.z;
        diff.x = p.x - v.origin.x;
        diff.y = p.y - v.origin.y;
        diff.z = p.z - v.origin.z;
        f32 curRadius = d->radius;
        f32 r2 = curRadius * d->radius;
        f32 d2 = PSVECDotProduct((const Vec*)&diff, (const Vec*)&diff);
        if (d2 < r2) {
            f32 t = d2 / r2;
            if (1.0f < t) {
                t = 1.0f;
            }
            t = t > 0.0f ? t : 0.0f;
            a = 255.0f * d->fogDensity;
            f32 f = Lerp(a, 0.0f, t);
            int add = f < 0.0f ? f - 0.5f : f + 0.5f;
            int al = add + (gFullScreenTints[i] >> 24);
            al = al > 0 ? al : 0;
            int c = al < 0xFF ? al : 0xFF;
            gFullScreenTints[i] = ARGB(c, d->fogColor >> 16, d->fogColor >> 8, d->fogColor);
        }
    }
}

int HandleEmitterSpawnEvent(const void* ev) {
    const SpawnEvent* e = (const SpawnEvent*)ev;
    EmitterDef* d = GetEmitterDefinition(e->id);
    SpawnEvent se = *e;
    if (d) {
        for (int i = 0; i < d->repeat; i++) {
            if (d->part.enabled) {
                SpawnParticleEffects(d, (Spawn*)&se);
            }
            if (d->chunk.enabled) {
                SpawnParticleChunks(d, (Spawn*)&se);
            }
            ((Spawn*)&se)->pos.x = ((Spawn*)&se)->pos.x + d->dpos.x;
            ((Spawn*)&se)->pos.y = ((Spawn*)&se)->pos.y + d->dpos.y;
            ((Spawn*)&se)->pos.z = ((Spawn*)&se)->pos.z + d->dpos.z;
        }
    }
    return 0x20;
}

int HandleEmitterFxEvent(const void* ev) {
    const s32* e = (const s32*)ev;
    for (int i = 0; i < lbl_804B9B7C.n; i++) {
        EmitterInst* in = &lbl_804B9B7C.data[i];
        if (in->fx == *e) {
            FireEmitterInst(in);
        }
    }
    return 4;
}

void FireEmitterInst(EmitterInst* in) {
    Spawn s;
    s.slot = in->slot;
    s.pos.x = in->pos.x;
    s.pos.y = in->pos.y;
    s.pos.z = in->pos.z;
    s.vel.x = in->vel.x;
    s.vel.y = in->vel.y;
    s.vel.z = in->vel.z;
    s.id = in->emitter;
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
    in->slot = s.slot;
}

}  // extern "C"
