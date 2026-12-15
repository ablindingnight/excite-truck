// Scripted-object events (0x801D21C0-0x801D32D0): "soevent" entries from race.res/sobj.val, trk_sobj.val
// and trackwob.val, sorted by id. When a car hits a scripted object whose id has an event class, the
// event can play hit effects (some held on the car for "dur" seconds, following it) and spawn up to 12
// mutable physics objects ("chunk%d", see mutphob) thrown off the object. Names are guesses apart
// from the strings.
// Talks to: mutphob, sphcoll, model, random, eve.
#include <string.h>
#include "game/common.h"
#include "game/phystask.h"
#include "game/random.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/vecmul.h"
#include "game/tscale.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/phobconfig.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"
#include "game/mathutil.h"

extern "C" {
void qsort(void* base, size_t n, size_t size, int (*cmp)(const void*, const void*));
void* search_sorted_array(const void* key, const void* base, u32 count, u32 size, int (*compare)(const void*, const void*));  // bsearch
void SetStaticCollEnabled(void* obj, int enabled);
int GetRacerCount(void);  // racer count
int mrModelLoad(const char* name, int a, int b);  // load a model
void mrModelUnload(int model);
int ParseHexMask(const char* name);  // chunk mask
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
void LoadPhobConfig(PhobConfig* config, ValueNode* node);
void LoadPhobConfigByName(PhobConfig* config, const char* name);
SpawnPhob* SpawnMutPhob(int model, int mask, const SoXform* xf, const SoVec* offset, const PhobConfig* config, SObj* src);
}

struct HitMsg {
    SoVec pos;     // offset 0x0
    ValVec3 vel;   // offset 0xC
    s16 surf;    // offset 0x18
    s32 effect;  // offset 0x1C
};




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

s32 gSoEventCount;  // event count
HeldEffect gHeldEffects[8];
SoEvent gSoEvents[32];

// Starts holding effect 'e' until 't' at world point 'p', kept in the car's frame.
extern CarBody* gCarBodies[];

extern "C" {

void ProcessSoEventEntries(const char* file);
void UnloadSpawnedModels(void);
void SortEventList(void);
SoEvent* FindSoEvent(int id);
void PlayHitEffects(const SoEffects* effects, const SoVec* pos, CarBody* car, int id);
void SpawnEventChunks(SoSpawn* spawn_config, SObj* obj, const SoVec* pos, const SoVec* vel, f32 mass);

void LoadSoEvents(void) {
    gSoEventCount = 0;
    ProcessSoEventEntries("race.res/sobj.val");
    ProcessSoEventEntries("trk_sobj.val");
    ProcessSoEventEntries("trackwob.val");
    SortEventList();
}

void SoEventEnd(void) { UnloadSpawnedModels(); }

// Replays the held effects at their points on each car.
void ReplayHeldEffects(void) {
    int n = GetRacerCount();
    f32 now = gPhysicsTime;
    HitMsg m;
    for (int i = 0; i < n; i++) {
        HeldEffect* h = &gHeldEffects[i];
        if (h->active) {
            if (now > h->time) {
                h->active = 0;
            } else {
                CarBody* car = gCarBodies[i];
                MulVec(&m.pos, &h->pos, (const SoVec*)&car->mtx.rot);
                m.pos.x += car->mtx.pos.x;
                m.pos.y += car->mtx.pos.y;
                m.pos.z += car->mtx.pos.z;
                m.vel = car->vel;
                m.surf = car->hint[0];
                m.effect = h->effect;
                AppendPhysMsg(10, &m, 0x20);
            }
        }
    }
}

// A car hit scripted object 'obj' at 'pos'.
void HandleCarHitSObj(SObj* obj, const SoVec* pos, CarBody* car) {
    if (IsCar(car)) {
        SoEvent* e = FindSoEvent(obj->id);
        if (e) {
            f32 speed = PSVECMag(&car->vel);
            if (e->effect.enabled && speed > e->effect.minSpeed) {
                PlayHitEffects(&e->effect, pos, car, obj->id);
            }
            if (e->spawn.enabled && speed > e->spawn.minSpeed) {
                SpawnEventChunks(&e->spawn, obj, pos, (SoVec*)&car->vel, car->mass);
                SetStaticCollEnabled(obj, 0);
            }
        } else if (obj->id > 0) {
            GamePanic("soevent: no such event class (%d)", obj->id);
        }
    }
}

int SetTriggerMinSpeed(SoTrigger* trigger, ValueNode* node) {
    if (node) {
        trigger->enabled = 1;
        trigger->minSpeed = node->GetFloat("min_speed", 0.0f);
    } else {
        trigger->enabled = 0;
    }
    return trigger->enabled;
}

void ParseEffectParameters(SoEffects* effects, ValueNode* node) {
    if (SetTriggerMinSpeed(effects, node)) {
        effects->count = 0;
        effects->effects[effects->count].id = -1;
        for (effects->count++; effects->count < 4; effects->count++) {
            char key[0x20];
            SafeSprintf(key, 0x20, "effect%d", effects->count);
            ValueNode* e = node->FindChild(key);
            if (!e) {
                break;
            }
            effects->effects[effects->count].id = e->GetIntValue("id");
            effects->effects[effects->count].dur = e->GetFloat("dur", 0.0f);
        }
    }
}

void ParseSpawnConfig(SoSpawn* spawn_config, ValueNode* node) {
    if (SetTriggerMinSpeed(spawn_config, node)) {
        if (node->Has("phob_config")) {
            LoadPhobConfigByName(&spawn_config->config, node->GetValue("phob_config"));
        } else {
            LoadPhobConfig(&spawn_config->config, node);
        }
        spawn_config->config.effect = node->GetInt("effect_id", -1);
        spawn_config->model = mrModelLoad(node->GetValue("model"), 0, 0);
        for (spawn_config->count = 0; spawn_config->count < 12; spawn_config->count++) {
            char key[0x20];
            SafeSprintf(key, 0x20, "chunk%d", spawn_config->count + 1);
            if (!node->FindChild(key)) {
                break;
            }
            ValueNode* c = node->FindChild(key);
            SoChunk* chunk = &spawn_config->chunks[spawn_config->count];
            chunk->offset = c->GetVec3Or("offset", ValV3(0.0f, 0.0f, 0.0f));
            chunk->throwVel = c->GetVec3Or("throw", ValV3(0.0f, 0.0f, 0.0f));
            if (c->Has("mask")) {
                chunk->mask = ParseHexMask(c->GetValue("mask"));
            } else {
                chunk->mask = -1;
            }
            bool own = c->FindChild("phob_config") != 0;
            if (own) {
                LoadPhobConfig(&chunk->config, c->FindChild("phob_config"));
                chunk->ownConfig = 1;
            } else {
                chunk->ownConfig = 0;
            }
            chunk->forceScale = c->GetFloat("f_scale", 1.0f);
            chunk->randScale = c->GetFloat("rand_f_scale", 0.0f);
        }
        if (spawn_config->count < 1) {
            spawn_config->chunks[0].mask = -1;
            spawn_config->chunks[0].offset.Set(0.0f, 0.0f, 0.0f);
            spawn_config->count = 1;
        }
    } else {
        spawn_config->model = -1;
        spawn_config->count = 0;
    }
}

void ProcessEventElement(ValueNode* node) {
    SoEvent* e = &gSoEvents[gSoEventCount];
    e->id = node->GetIntValue("id");
    ParseEffectParameters(&e->effect, node->FindChild("effect"));
    ParseSpawnConfig(&e->spawn, node->FindChild("spawn"));
    gSoEventCount++;
}

void ProcessSoEventEntries(const char* file) {
    ValueTable* table = TryLoadValueTable(file);
    if (table) {
        for (int i = 0; table->GetChild(i); i++) {
            ValueNode* node = table->GetChild(i);
            if (strncmp(node->GetName(), "soevent", 7) == 0) {
                ProcessEventElement(node);
            }
        }
        FreeValueTable(table);
    }
}

void UnloadSpawnedModels(void) {
    for (int i = 0; i < gSoEventCount; i++) {
        if (gSoEvents[i].spawn.model != -1) {
            mrModelUnload(gSoEvents[i].spawn.model);
        }
    }
}

int CompareSoEventIds(const void* a, const void* b) { return ((const SoEvent*)a)->id - ((const SoEvent*)b)->id; }

void SortEventList(void) { qsort(gSoEvents, gSoEventCount, sizeof(SoEvent), CompareSoEventIds); }

SoEvent* FindSoEvent(int id) {
    if (id <= 0) {
        return 0;
    }
    return (SoEvent*)search_sorted_array(&id, gSoEvents, gSoEventCount, sizeof(SoEvent), CompareSoEventIds);
}

// Plays the event's hit effects; the ones with a duration are held on the car.
void PlayHitEffects(const SoEffects* effects, const SoVec* pos, CarBody* car, int id) {
    HitMsg m;
    m.pos = *pos;
    m.vel = car->vel;
    m.surf = car->hint[0];
    for (int i = 0; i < effects->count; i++) {
        int effect = effects->effects[i].id;
        if (effect < 0) {
            effect = id;
        }
        m.effect = effect;
        AppendPhysMsg(10, &m, 0x20);
        if (IsCar(car)) {
            HeldEffect* held = &gHeldEffects[car->index];
            f32 now = gPhysicsTime;
            const SoEffect* e = &effects->effects[i];
            held->active = 1;
            held->effect = m.effect;
            held->time = e->dur + now;
            held->pos.x = pos->x - car->mtx.pos.x;
            held->pos.y = pos->y - car->mtx.pos.y;
            held->pos.z = pos->z - car->mtx.pos.z;
            MulVecTSelf(&held->pos, (const SoVec*)&car->mtx.rot);
        }
    }
}

// Spawns the event's chunks at the object and throws them.
void SpawnEventChunks(SoSpawn* spawn_config, SObj* obj, const SoVec* pos, const SoVec* vel, f32 mass) {
    SoXform xf(obj->xf.rot);
    SoVec v = *vel;
    TScale(&v, &v, mass / 0.016683351f);
    for (int i = 0; i < spawn_config->count; i++) {
        SoChunk* chunk = &spawn_config->chunks[i];
        SoVec at;
        TScale(&at, &chunk->offset, -1.0f);
        MulVec(&xf.pos, &chunk->offset, (const SoVec*)&obj->xf.rot);
        const SoVec& origin = obj->xf.pos;
        xf.pos.x += origin.x;
        xf.pos.y += origin.y;
        xf.pos.z += origin.z;
        const PhobConfig* cfg = chunk->ownConfig ? &chunk->config : &spawn_config->config;
        int surf = chunk->ownConfig ? chunk->config.surf : spawn_config->config.surf;
        SpawnPhob* p = SpawnMutPhob(spawn_config->model, chunk->mask, &xf, &at, cfg, obj);
        SoVec f;
        TScale(&f, &v, chunk->forceScale);
        ValVec3 hit = *(const ValVec3*)pos;
        p->Push(&f, (const SoVec*)&hit, surf, 0);
        f32 pm = p->mass / 0.016683351f;
        f.x = chunk->throwVel.x * pm;
        f.y = chunk->throwVel.y * pm;
        f.z = chunk->throwVel.z * pm;
        p->Push(&f, &xf.pos, surf, 0);
        f.Set(GetRandomFloatInRange(4, 0.0f, 1.0f), GetRandomFloatInRange(4, 0.0f, 1.0f), GetRandomFloatInRange(4, 0.0f, 1.0f));
        if (!((f32)__fabs(PSVECDotProduct((const Vec*)&f, (const Vec*)&f)) <= __float_epsilon[0])) {
            PSVECNormalize((const Vec*)&f, (Vec*)&f);
            f32 r = GetRandomFloatInRange(4, 0.0f, chunk->randScale);
            f.x *= r;
            f.y *= r;
            f.z *= r;
            p->Push(&f, &xf.pos, surf, 0);
        }
    }
}

}
