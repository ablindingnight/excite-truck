// Scripted hits on solids that would break signs. No sign breaks this way in the US game (see below). In Excite Race,
// Challenge, Versus and Tutorial, race setup still loads and sorts the "soevent" entries by event id. A physics restart
// or replay keeps that list. Race cleanup releases the models (phystask.cpp).
// On a hit, the truck's speed in m/s would have to beat each trigger's "min_speed" separately. The effect would
// play at the hit point. The spawn would throw up to 12 pieces ("chunk%d", four per sign) and disable the solid.
// This is the scripted part of a hit on an enabled solid. The ordinary collision still works (sphcoll.cpp).
// Never acts in the US game: no US solid has an event id above 0, so FindSoEvent always returns null. All 5,839
// track.sol solids have 0; placed track objects get -1 (the only descriptions with "sobj_event", 100, are never
// placed), trees and pickups their negative handles, walls -1; and only the "surfchange" sequence event calls
// SetEventId, which no US data has. So HandleCarHitSObj runs on every car hit and does nothing, and the hit effects,
// held effects, chunks and the "no such event class" panic never run. LoadSoEvents still reads the two sign events
// (100 and 101, race.res/sobj.val) and loads bluesign.mod and redsign.mod, never used; trk_sobj.val ships nowhere and
// no trackwob.val has a soevent entry.
// ReplayHeldEffects finds nothing to repeat each tick, even paused. Unused: it would repeat each truck's last hit
// effect up to and including its expiry time. For both signs that is the hit's own physics time. Unrelated to replays.
// Talks to: mutphob, sphcoll, model, random, eve.
#include "game/raceopts.h"
#include "game/sphcoll.h"
#include "game/physics.h"
#include <string.h>
#include "game/common.h"
#include "game/partemit.h"
#include "game/model.h"
#include "game/phystask.h"
#include "game/random.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/vecmul.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/mutphob.h"
#include "game/shapes.h"
#include "game/phobconfig.h"
#include <revolution/MTX/vec.h>
#include <stdlib.h>
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/floatops.h"
#include "game/deity.h"
#include "game/vec3_inl.h"
#include "game/soevent.h"
#include "game/physmsg.h"

extern "C" {
void* search_sorted_array(const void* key, const void* base, u32 count, u32 size,
                          int (*compare)(const void*, const void*));  // bsearch
}

// Never active in the US game: PlayHitEffects, the only code that turns active on, never runs (see top). A hit effect
// kept playing on a car, at a point in the car's frame, until 'time'.
struct HeldEffect {
    u8 active;   // offset 0x0
    s32 effect;  // offset 0x4
    f32 time;    // offset 0x8
    RVec3 pos;     // offset 0xC
};

struct SoEffect {
    s32 id;   // offset 0x0: < 0 = the object's own id
    f32 dur;  // offset 0x4: > 0 = held on the car
};

struct SoTrigger {
    u8 enabled;    // offset 0x0
    // "min_speed": a hit must be faster.
    f32 minSpeed;  // offset 0x4
};

struct SoEffects : SoTrigger {
    // Entry 0 (id -1) plays the object's own effect; 1 to 3 come from "effect1" to "effect3" (none ships).
    SoEffect effects[4];  // offset 0x8
    s32 count;            // offset 0x28
};

struct SoChunk {
    // Set when the chunk node has its own "phob_config", else the spawn's is used.
    u8 ownConfig;       // offset 0x0
    PhobConfig config;  // offset 0x4
    // The chunk's "offset", in the hit object's frame.
    RVec3 offset;         // offset 0x38
    // "throw": a velocity also given to the piece.
    RVec3 throwVel;       // offset 0x44
    // "f_scale": scales the push from the car's velocity and mass.
    f32 forceScale;     // offset 0x50
    // "rand_f_scale": the most force of the extra random push.
    f32 randScale;      // offset 0x54
    // "mask" (hex) passed to SpawnMutPhob with the model; -1 without one.
    s32 mask;           // offset 0x58
};

struct SoSpawn : SoTrigger {
    // The spawn's phob settings, for chunks without their own.
    PhobConfig config;  // offset 0x8
    // The spawn's "model", -1 when the event has no spawn.
    s32 model;          // offset 0x3C
    // "chunk1" to "chunk12"; one default piece when none is listed.
    SoChunk chunks[12]; // offset 0x40
    s32 count;          // offset 0x490
};

struct SoEvent {
    // The event node's "id"; the events are sorted by it.
    s32 id;            // offset 0x0
    SoEffects effect;  // offset 0x4
    SoSpawn spawn;     // offset 0x30
};

s32 gSoEventCount;  // event count
HeldEffect gHeldEffects[8];
SoEvent gSoEvents[32];

// The table loader, lookup and hit handlers used below.

void ProcessSoEventEntries(const char* file);
void UnloadSpawnedModels(void);
void SortEventList(void);
SoEvent* FindSoEvent(int id);
void PlayHitEffects(const SoEffects* effects, const RVec3* pos, CarBody* car, int id);
void SpawnEventChunks(SoSpawn* spawn_config, StaticCollObject* obj, const RVec3* pos, const RVec3* vel, f32 mass);

// Clears the event count, tries three event tables and sorts the resulting list.
void LoadSoEvents(void) {
    gSoEventCount = 0;
    ProcessSoEventEntries("race.res/sobj.val");
    ProcessSoEventEntries("trk_sobj.val");
    ProcessSoEventEntries("trackwob.val");
    SortEventList();
}

// Unloads the spawn model for each static object event whose model handle differs from -1.
void SoEventEnd(void) { UnloadSpawnedModels(); }

// Never sends anything in the US game: it runs every physics tick, but no effect is ever held (see top). Replays the
// held effects at their points on each car.
void ReplayHeldEffects(void) {
    int n = GetRacerCount();
    f32 now = gPhysicsTime;
    Spawn m;
    for (int i = 0; i < n; i++) {
        HeldEffect* h = &gHeldEffects[i];
        if (h->active) {
            if (now > h->time) {
                h->active = 0;
            } else {
                CarBody* car = gCarBodies[i];
                MulVec(&m.pos, &h->pos, &car->mtx.rot.x);
                AddVec3(&m.pos, m.pos, car->mtx.pos);
                m.vel = car->vel;
                m.slot = car->hint[0];
                m.id = h->effect;
                AppendPhysMsg(kPhysMsgEmitterSpawn, &m, sizeof(m));
            }
        }
    }
}

// Never acts in the US game: StaticCollObject::OnCarHit calls it for each hit on an enabled solid, but no US
// solid has an event id above 0 (see top), so FindSoEvent returns null and the panic is skipped. A car hit scripted
// object 'obj' at 'pos'.
void HandleCarHitSObj(StaticCollObject* obj, const RVec3* pos, CarBody* car) {
    if (IsCar(car)) {
        SoEvent* e = FindSoEvent(obj->event_id);
        if (e) {
            f32 speed = PSVECMag(&car->vel);
            if (e->effect.enabled && speed > e->effect.minSpeed) {
                PlayHitEffects(&e->effect, pos, car, obj->event_id);
            }
            if (e->spawn.enabled && speed > e->spawn.minSpeed) {
                SpawnEventChunks(&e->spawn, obj, pos, &car->vel, car->mass);
                SetStaticCollEnabled(obj, 0);
            }
        } else if (obj->event_id > 0) {
            GamePanic("soevent: no such event class (%d)", obj->event_id);
        }
    }
}

// Enables trigger and reads its min_speed (default 0) when node is
// non-null, else disables it; returns the resulting enabled flag.
int SetTriggerMinSpeed(SoTrigger* trigger, ValueNode* node) {
    if (node) {
        trigger->enabled = 1;
        trigger->minSpeed = node->GetFloat("min_speed", 0.0f);
    } else {
        trigger->enabled = 0;
    }
    return trigger->enabled;
}

// With a node: enables the trigger with its min_speed, sets effect 0 to id -1, then reads effect1 to effect3 ("id",
// "dur") until one is missing; count is 1 plus the number read. Without a node the trigger is disabled.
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

// Reads a spawn for ProcessEventElement. A spawn node can list up to
// twelve pieces, with one default piece when the list is empty.
void ParseSpawnConfig(SoSpawn* spawn_config, ValueNode* node) {
    // If the spawn node exists: min_speed, phob config, effect_id, model and chunk1..chunk12 (up to the first missing
    // one); otherwise model -1 and no chunks.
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
        // If no chunk nodes were listed, chunk 0 gets mask -1 and a zero offset, and the count is 1.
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

// Reads the ID and parses the effect and spawn settings into the next event before incrementing the count.
void ProcessEventElement(ValueNode* node) {
    SoEvent* e = &gSoEvents[gSoEventCount];
    e->id = node->GetIntValue("id");
    ParseEffectParameters(&e->effect, node->FindChild("effect"));
    ParseSpawnConfig(&e->spawn, node->FindChild("spawn"));
    gSoEventCount++;
}

// Loads the value table in file if it exists and passes each child whose name starts with "soevent" to
// ProcessEventElement, which adds an event to gSoEvents; then frees the table.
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

// Unloads each event's spawn model except -1, leaving the stored model values unchanged.
void UnloadSpawnedModels(void) {
    for (int i = 0; i < gSoEventCount; i++) {
        if (gSoEvents[i].spawn.model != -1) {
            mrModelUnload(gSoEvents[i].spawn.model);
        }
    }
}

// Subtracts the second ID from the first to order events and compare a search key with an event.
int CompareSoEventIds(const void* a, const void* b) { return ((const SoEvent*)a)->id - ((const SoEvent*)b)->id; }

// Sorts the collected static object events by increasing ID for FindSoEvent's search, which never runs in the US.
void SortEventList(void) { qsort(gSoEvents, gSoEventCount, sizeof(SoEvent), CompareSoEventIds); }

// Always null in the US game: no US solid has an event id above 0 (see top). Returns null for nonpositive IDs. For a
// positive ID, searches the sorted event table and returns the match or null.
SoEvent* FindSoEvent(int id) {
    if (id <= 0) {
        return 0;
    }
    return (SoEvent*)search_sorted_array(&id, gSoEvents, gSoEventCount, sizeof(SoEvent), CompareSoEventIds);
}

// Unused: its only caller, HandleCarHitSObj, never finds an event (no US solid has an event id above 0). Plays the
// event's hit effects. Each overwrites the same held slot for that truck, even when its duration is zero.
void PlayHitEffects(const SoEffects* effects, const RVec3* pos, CarBody* car, int id) {
    Spawn m;
    m.pos = *pos;
    m.vel = car->vel;
    m.slot = car->hint[0];
    for (int i = 0; i < effects->count; i++) {
        int effect = effects->effects[i].id;
        if (effect < 0) {
            effect = id;
        }
        m.id = effect;
        AppendPhysMsg(kPhysMsgEmitterSpawn, &m, sizeof(m));
        if (IsCar(car)) {
            HeldEffect* held = &gHeldEffects[car->index];
            f32 now = gPhysicsTime;
            const SoEffect* e = &effects->effects[i];
            held->active = 1;
            held->effect = m.id;
            held->time = e->dur + now;
            SubtractVec3(&held->pos, *pos, car->mtx.pos);
            MulVecTSelf(&held->pos, &car->mtx.rot.x);
        }
    }
}

// Unused: like PlayHitEffects, reached only from HandleCarHitSObj, which never finds an event (see top). Spawns the
// event's chunks at the object and throws them. Each would get three one-step pushes: the truck's velocity times its
// mass (scaled by "f_scale"), the chunk's "throw" velocity, and a random one up to "rand_f_scale".
void SpawnEventChunks(SoSpawn* spawn_config, StaticCollObject* obj, const RVec3* pos, const RVec3* vel, f32 mass) {
    ValMatrix xf;
    xf.rot = obj->pose.rot;
    RVec3 v;
    v = *vel;
    ScaleVector(&v, v, mass / kFrameTime);
    for (int i = 0; i < spawn_config->count; i++) {
        SoChunk* chunk = &spawn_config->chunks[i];
        RVec3 at;
        ScaleVector(&at, chunk->offset, -1.0f);
        MulVec(&xf.pos, &chunk->offset, &obj->pose.rot.x);
        const RVec3& origin = obj->pose.pos;
        xf.pos.x += origin.x;
        xf.pos.y += origin.y;
        xf.pos.z += origin.z;
        const PhobConfig* cfg = chunk->ownConfig ? &chunk->config : &spawn_config->config;
        int surf = chunk->ownConfig ? chunk->config.surf : spawn_config->config.surf;
        MutPhob* p = SpawnMutPhob(spawn_config->model, chunk->mask, &xf, &at, cfg, obj);
        RVec3 f;
        ScaleVector(&f, v, chunk->forceScale);
        RVec3 hit = *pos;
        p->OnHit(&f, &hit, surf, 0);
        f32 pm = p->mass / kFrameTime;
        ScaleVector(&f, chunk->throwVel, pm);
        p->OnHit(&f, &xf.pos, surf, 0);
        f.Set(GetRandomFloatInRange(4, 0.0f, 1.0f), GetRandomFloatInRange(4, 0.0f, 1.0f),
              GetRandomFloatInRange(4, 0.0f, 1.0f));
        if (!(FAbs(PSVECDotProduct(&f, &f)) <= FLT_EPSILON)) {
            PSVECNormalize(&f, &f);
            f32 r = GetRandomFloatInRange(4, 0.0f, chunk->randScale);
            ScaleVector(&f, f, r);
            p->OnHit(&f, &xf.pos, surf, 0);
        }
    }
}
