// Scripted-object events (0x801D21C0-0x801D32D0): "soevent" entries from race.res/sobj.val, trk_sobj.val
// and trackwob.val, sorted by id. When a car hits a scripted object whose id has an event class, the
// event can play hit effects (some held on the car for "dur" seconds, following it) and spawn up to 12
// mutable physics objects ("chunk%d", see mutphob) thrown off the object. Names are guesses apart
// from the strings.
#include "game/common.h"
#include "game/carbody.h"
#include "game/phobconfig.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"
#include "game/mathutil.h"

extern "C" {
int strncmp(const char* a, const char* b, size_t n);
void qsort(void* base, size_t n, size_t size, int (*cmp)(const void*, const void*));
void* fn_800241DC(const void* key, const void* base, u32 n, u32 size, int (*cmp)(const void*, const void*));  // bsearch
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);  // random float
ValueTable* fn_80131810(const char* name);
void FreeValueTable(ValueTable* table);
int SafeSprintf(char* buf, int size, const char* fmt, ...);  // snprintf
void fn_801796CC(u8 type, const void* data, u32 n);
void SetStaticCollEnabled(void* obj, int a);
int GetRacerCount(void);  // racer count
int mrModelLoad(const char* name, int a, int b);  // load a model
void mrModelUnload(int model);
int ParseHexMask(const char* name);  // chunk mask
void fn_802E317C(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
}

extern f32 gPhysicsTime;      // race time
extern f32 __float_epsilon[];    // FLT_EPSILON

struct SoVec {
    SoVec(void) {}
    void Set(f32 x_, f32 y_, f32 z_) {
        x = x_;
        y = y_;
        z = z_;
    }
    SoVec& operator=(const ValVec3& v) {
        x = v.x;
        y = v.y;
        z = v.z;
        return *this;
    }
    f32 x;
    f32 y;
    f32 z;
};

// GetVec3Or and GetPointOr take their default by value (as ValueNode in game/common.h).
class ValueNodeV {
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
    virtual ValueNodeV* FindChild(const char* name);
};

// soevent's view of a .val file root (common.h ValueTable), with ValueNodeV entries.
class SoValueTable {
public:
    virtual ValueNodeV* FindChild(const char* name);  // 0x8
    virtual ValueNodeV* GetChild(int index);          // 0xC
};

static inline int IsCar(const CarBody* o) {
    u32 t = o->type;
    int r = 0;
    if (t == 'CAR ' || t == 'PCAR' || t == 'ACAR' || t == 'NCAR') {
        r = 1;
    }
    return r;
}

// The scripted object's rotation rows and pose. Were "Basis"/"Xform", names other units use for different structs
// (port ODR). /* Helper names unproven */
struct SoBasis {
    SoBasis(void) {}
    ValVec3 x, y, z;
};

struct SoXform {
    SoXform(const SoBasis& r) : rot(r) {}
    SoBasis rot;  // offset 0x0
    SoVec pos;    // offset 0x24
};

// The scripted object that was hit.
struct SObj {
    u8 pad0[0x4];
    SoXform xf;  // offset 0x4
    s32 id;    // offset 0x34
};

// A spawned physics object (mutphob).
class SpawnPhob {
public:
    virtual void vf08(void);
    virtual ~SpawnPhob(void);  // 0x0C (CarBody/RigidBody family: Init at 0x08, destructor at 0x0C)
    virtual void vf10(void);
    virtual void vf14(void);
    virtual void vf18(void);
    virtual void vf1C(void);
    virtual void vf20(void);
    virtual void vf24(void);
    virtual void vf28(void);
    virtual void vf2C(void);
    virtual void vf30(void);
    virtual void vf34(void);
    virtual void vf38(void);
    virtual void vf3C(void);
    virtual void vf40(void);
    virtual void vf44(void);
    virtual void Push(const SoVec* force, const SoVec* at, int surf, int a);  // 0x48

    u8 pad[0xD4 - 0x4];
    f32 mass;  // offset 0xD4
};

extern "C" {
void LoadPhobConfig(PhobConfig* c, ValueNodeV* t);
void LoadPhobConfigByName(PhobConfig* c, const char* name);
SpawnPhob* SpawnMutPhob(int model, int chunk, const SoXform* xf, const SoVec* offset, const PhobConfig* c, SObj* obj);
}

struct HitMsg {
    SoVec pos;     // offset 0x0
    SoVec vel;     // offset 0xC
    s16 surf;    // offset 0x18
    s32 effect;  // offset 0x1C
};


static inline void Scale(SoVec* out, const SoVec* in, f32 s) {
    out->x = in->x * s;
    out->y = in->y * s;
    out->z = in->z * s;
}

static inline void MulVec(SoVec* out, const SoVec* in, const SoVec* m) {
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

// v = transpose(m) * v, in place.
static inline void MulVecTSelf(SoVec* v, const SoVec* m) {
    f32 x = Dot3(v->x, m[0].x, v->y, m[0].y, v->z, m[0].z);
    f32 y = Dot3(v->x, m[1].x, v->y, m[1].y, v->z, m[1].z);
    f32 z = Dot3(v->x, m[2].x, v->y, m[2].y, v->z, m[2].z);
    v->x = x;
    v->y = y;
    v->z = z;
}

// A hit effect kept playing on a car, at a point in the car's frame, until 'time'.
struct HeldEffect {
    u8 active;   // offset 0x0
    s32 effect;  // offset 0x4
    f32 time;    // offset 0x8
    SoVec pos;     // offset 0xC
};

struct SoEffect {
    s32 id;   // offset 0x0: < 0 = the object's own id
    f32 dur;  // offset 0x4: > 0 = held on the car
};

struct SoTrigger {
    u8 enabled;    // offset 0x0
    f32 minSpeed;  // offset 0x4
};

struct SoEffects : SoTrigger {
    SoEffect effects[4];  // offset 0x8
    s32 count;            // offset 0x28
};

struct SoChunk {
    u8 ownConfig;       // offset 0x0
    PhobConfig config;  // offset 0x4
    SoVec offset;         // offset 0x38
    SoVec throwVel;       // offset 0x44
    f32 forceScale;     // offset 0x50
    f32 randScale;      // offset 0x54
    s32 mask;           // offset 0x58
};

struct SoSpawn : SoTrigger {
    PhobConfig config;  // offset 0x8
    s32 model;          // offset 0x3C
    SoChunk chunks[12]; // offset 0x40
    s32 count;          // offset 0x490
};

struct SoEvent {
    s32 id;            // offset 0x0
    SoEffects effect;  // offset 0x4
    SoSpawn spawn;     // offset 0x30
};

ModuleTag lbl_8055E928;
s32 lbl_8055E930;  // event count
HeldEffect lbl_80438898[8];
SoEvent lbl_80438958[32];

// Starts holding effect 'e' until 't' at world point 'p', kept in the car's frame.
extern CarBody* lbl_804348E8[];

extern "C" {

void ProcessSoEventEntries(const char* file);
void UnloadSpawnedModels(void);
void SortEventList(void);
SoEvent* CreateEventInstance(int id);
void PlayHitEffects(const SoEffects* s, const SoVec* pos, CarBody* car, int id);
void SpawnEventChunks(SoSpawn* s, SObj* obj, const SoVec* pos, const SoVec* vel, f32 mass);

void LoadTrackObjectResources(void) {
    lbl_8055E930 = 0;
    ProcessSoEventEntries("race.res/sobj.val");
    ProcessSoEventEntries("trk_sobj.val");
    ProcessSoEventEntries("trackwob.val");
    SortEventList();
}

void fn_801D2210(void) { UnloadSpawnedModels(); }

// Replays the held effects at their points on each car.
void ReplayHeldEffects(void) {
    int n = GetRacerCount();
    f32 now = gPhysicsTime;
    HitMsg m;
    for (int i = 0; i < n; i++) {
        HeldEffect* h = &lbl_80438898[i];
        if (h->active) {
            if (now > h->time) {
                h->active = 0;
            } else {
                CarBody* car = lbl_804348E8[i];
                MulVec(&m.pos, &h->pos, (const SoVec*)&car->mtx.rot);
                m.pos.x += car->mtx.pos.x;
                m.pos.y += car->mtx.pos.y;
                m.pos.z += car->mtx.pos.z;
                m.vel = *(const SoVec*)&car->vel;
                m.surf = car->hint[0];
                m.effect = h->effect;
                fn_801796CC(10, &m, 0x20);
            }
        }
    }
}

// A car hit scripted object 'obj' at 'pos'.
void HandleCarHitSObj(SObj* obj, const SoVec* pos, CarBody* car) {
    if (IsCar(car)) {
        SoEvent* e = CreateEventInstance(obj->id);
        if (e) {
            f32 speed = PSVECMag((const Vec*)&car->vel);
            if (e->effect.enabled && speed > e->effect.minSpeed) {
                PlayHitEffects(&e->effect, pos, car, obj->id);
            }
            if (e->spawn.enabled && speed > e->spawn.minSpeed) {
                SpawnEventChunks(&e->spawn, obj, pos, (SoVec*)&car->vel, car->mass);
                SetStaticCollEnabled(obj, 0);
            }
        } else if (obj->id > 0) {
            fn_802E317C("soevent: no such event class (%d)", obj->id);
        }
    }
}

int SetTriggerMinSpeed(SoTrigger* s, ValueNodeV* t) {
    if (t) {
        s->enabled = 1;
        s->minSpeed = t->GetFloat("min_speed", 0.0f);
    } else {
        s->enabled = 0;
    }
    return s->enabled;
}

void ParseEffectParameters(SoEffects* s, ValueNodeV* t) {
    if (SetTriggerMinSpeed(s, t)) {
        s->effects[s->count = 0].id = -1;
        for (s->count++; s->count < 4; s->count++) {
            char key[0x20];
            SafeSprintf(key, 0x20, "effect%d", s->count);
            ValueNodeV* e = t->FindChild(key);
            if (!e) {
                break;
            }
            s->effects[s->count].id = e->GetIntValue("id");
            s->effects[s->count].dur = e->GetFloat("dur", 0.0f);
        }
    }
}

void ParseSpawnConfig(SoSpawn* s, ValueNodeV* t) {
    if (SetTriggerMinSpeed(s, t)) {
        if (t->Has("phob_config")) {
            LoadPhobConfigByName(&s->config, t->GetValue("phob_config"));
        } else {
            LoadPhobConfig(&s->config, t);
        }
        s->config.effect = t->GetInt("effect_id", -1);
        s->model = mrModelLoad(t->GetValue("model"), 0, 0);
        for (s->count = 0; s->count < 12; s->count++) {
            char key[0x20];
            SafeSprintf(key, 0x20, "chunk%d", s->count + 1);
            if (!t->FindChild(key)) {
                break;
            }
            ValueNodeV* c = t->FindChild(key);
            SoChunk* k = &s->chunks[s->count];
            k->offset = c->GetVec3Or("offset", ValV3(0.0f, 0.0f, 0.0f));
            k->throwVel = c->GetVec3Or("throw", ValV3(0.0f, 0.0f, 0.0f));
            if (c->Has("mask")) {
                k->mask = ParseHexMask(c->GetValue("mask"));
            } else {
                k->mask = -1;
            }
            bool own = c->FindChild("phob_config") != 0;
            if (own) {
                LoadPhobConfig(&k->config, c->FindChild("phob_config"));
                k->ownConfig = 1;
            } else {
                k->ownConfig = 0;
            }
            k->forceScale = c->GetFloat("f_scale", 1.0f);
            k->randScale = c->GetFloat("rand_f_scale", 0.0f);
        }
        if (s->count < 1) {
            s->chunks[0].mask = -1;
            s->chunks[0].offset.Set(0.0f, 0.0f, 0.0f);
            s->count = 1;
        }
    } else {
        s->model = -1;
        s->count = 0;
    }
}

void ProcessEventElement(ValueNodeV* t) {
    SoEvent* e = &lbl_80438958[lbl_8055E930];
    e->id = t->GetIntValue("id");
    ParseEffectParameters(&e->effect, t->FindChild("effect"));
    ParseSpawnConfig(&e->spawn, t->FindChild("spawn"));
    lbl_8055E930++;
}

void ProcessSoEventEntries(const char* file) {
    SoValueTable* table = (SoValueTable*)fn_80131810(file);
    if (table) {
        for (int i = 0; table->GetChild(i); i++) {
            ValueNodeV* t = table->GetChild(i);
            if (strncmp(t->GetName(), "soevent", 7) == 0) {
                ProcessEventElement(t);
            }
        }
        FreeValueTable((ValueTable*)table);
    }
}

void UnloadSpawnedModels(void) {
    for (int i = 0; i < lbl_8055E930; i++) {
        if (lbl_80438958[i].spawn.model != -1) {
            mrModelUnload(lbl_80438958[i].spawn.model);
        }
    }
}

int CompareSoEventIds(const void* a, const void* b) { return ((const SoEvent*)a)->id - ((const SoEvent*)b)->id; }

void SortEventList(void) { qsort(lbl_80438958, lbl_8055E930, sizeof(SoEvent), CompareSoEventIds); }

SoEvent* CreateEventInstance(int id) {
    if (id <= 0) {
        return 0;
    }
    return (SoEvent*)fn_800241DC(&id, lbl_80438958, lbl_8055E930, sizeof(SoEvent), CompareSoEventIds);
}

// Plays the event's hit effects; the ones with a duration are held on the car.
void PlayHitEffects(const SoEffects* s, const SoVec* pos, CarBody* car, int id) {
    HitMsg m;
    m.pos = *pos;
    m.vel = *(const SoVec*)&car->vel;
    m.surf = car->hint[0];
    for (int i = 0; i < s->count; i++) {
        int effect = s->effects[i].id;
        if (effect < 0) {
            effect = id;
        }
        m.effect = effect;
        fn_801796CC(10, &m, 0x20);
        if (IsCar(car)) {
            HeldEffect* held = &lbl_80438898[car->index];
            f32 now = gPhysicsTime;
            const f32& duration = s->effects[i].dur;
            held->active = 1;
            held->effect = m.effect;
            held->time = duration + now;
            held->pos.x = pos->x - car->mtx.pos.x;
            held->pos.y = pos->y - car->mtx.pos.y;
            held->pos.z = pos->z - car->mtx.pos.z;
            MulVecTSelf(&held->pos, (const SoVec*)&car->mtx.rot);
        }
    }
}

// Spawns the event's chunks at the object and throws them.
void SpawnEventChunks(SoSpawn* s, SObj* obj, const SoVec* pos, const SoVec* vel, f32 mass) {
    SoXform xf(obj->xf.rot);
    SoVec v = *vel;
    Scale(&v, &v, mass / 0.016683351f);
    for (int i = 0; i < s->count; i++) {
        SoChunk* c = &s->chunks[i];
        SoVec at;
        Scale(&at, &c->offset, -1.0f);
        MulVec(&xf.pos, &c->offset, (const SoVec*)&obj->xf.rot);
        const SoVec& origin = obj->xf.pos;
        xf.pos.x += origin.x;
        xf.pos.y += origin.y;
        xf.pos.z += origin.z;
        const PhobConfig* cfg = c->ownConfig ? &c->config : &s->config;
        int surf = c->ownConfig ? c->config.surf : s->config.surf;
        SpawnPhob* p = SpawnMutPhob(s->model, c->mask, &xf, &at, cfg, obj);
        SoVec f;
        Scale(&f, &v, c->forceScale);
        ValVec3 hit = *(const ValVec3*)pos;
        p->Push(&f, (const SoVec*)&hit, surf, 0);
        f32 pm = p->mass / 0.016683351f;
        f.x = c->throwVel.x * pm;
        f.y = c->throwVel.y * pm;
        f.z = c->throwVel.z * pm;
        p->Push(&f, &xf.pos, surf, 0);
        f.Set(GetRandomFloatInRange(4, 0.0f, 1.0f), GetRandomFloatInRange(4, 0.0f, 1.0f), GetRandomFloatInRange(4, 0.0f, 1.0f));
        if (!((f32)__fabs(PSVECDotProduct((const Vec*)&f, (const Vec*)&f)) <= __float_epsilon[0])) {
            PSVECNormalize((const Vec*)&f, (Vec*)&f);
            f32 r = GetRandomFloatInRange(4, 0.0f, c->randScale);
            f.x *= r;
            f.y *= r;
            f.z *= r;
            p->Push(&f, &xf.pos, surf, 0);
        }
    }
}

}
