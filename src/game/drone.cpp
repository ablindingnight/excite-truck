// Unused: scenery would move along preset routes. These moving models, called drones,
// are separate from rival trucks. No course has the track.grf file needed for the routes.
// 1. When a route needs a model, pick a spare at random from the group named by the
//    route. If all models are busy, skip this departure. A missing group would stop
//    the game. When time stops, keep drawing models on their routes but stop moving them.
// 2. On a route of straight sections, wait a random time before the first departure
//    and between departures. Vary speed along each section. If another section follows,
//    turn toward the next section and blend the sideways directions marked at the start
//    and end of the current section. Return the model to its group at the end of the route.
// 3. A curved route would either send out one model at setup or start departures as
//    soon as time advances and repeat at random intervals. Move along a smooth curve
//    through the marked points, blending the model's orientation and brightness between points.
// 4. The course settings choose how a curved route ends. The model would circle back
//    to the start and keep going, turn around and retrace the route, or leave the route
//    and become available to its group again.
// Talks to: graf, trackgrf, trkefx, mlist, model, mrender and random.
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/mlist.h"
#include "game/model.h"
#include "game/random.h"
#include "game/trkefx.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"
#include "game/byteswap.h"
#include <math.h>


#include "game/quat.h"

#include "game/mathutil.h"

#include "game/mtx33.h"

// A track object instance handed to its handler.
#include "game/tobj.h"

#include "game/trackinst.h"
#include "game/vec3_inl.h"
#include "game/floatops.h"
// Every handler's base (vtable slots 0x8-0x2C).
#include "game/trackmod.h"
#include "game/mat3_inl.h"

// One key of a linear path (0x20).
struct LinearKey {
    ValVec3 pos;  // offset 0x0
    // Unused: the drone's side (x) axis at this key; Advance blends it toward the next key's.
    ValVec3 side;  // offset 0xC
    // Unused: speed at the start and end of the segment that begins at this key; Advance blends between them.
    f32 speed0;  // offset 0x18
    f32 speed1;  // offset 0x1C
};

// A linear path's object data; the name is the drone pool. A drone object's data is read through this struct too
// (and HermitePathData): only its name, the pool it joins.
struct LinearPathData {
    char name[0x10];       // offset 0x0
    LinearKey keys[24];    // offset 0x10
    s32 count;             // offset 0x310
    // Unused: seconds between drones, a random time from intervalMin to intervalMax.
    f32 intervalMin;       // offset 0x314
    f32 intervalMax;       // offset 0x318
};

// One key of a Hermite path (0x24).
struct HermiteKey {
    ValVec3 pos;  // offset 0x0
    Quat rot;   // offset 0xC
    // Unused: render light scale the drone is drawn with, blended between keys.
    f32 lightScale;  // offset 0x1C
    // Unused: progress per second along the segment from this key, which takes 1 / rate seconds.
    f32 rate;   // offset 0x20
};

// The key at an index on a path that runs forward and then back (mirrored at the ends), over a key array and its count.
// HermitePathData::Ping uses it, and UpdateReverse calls it on its own keys/count locals.
static inline HermiteKey* PingK(HermiteKey* keys, int count, int i) {
    if (i >= count && i < count * 2) {
        return &keys[count * 2 - i - 1];
    }
    if (i >= 0) {
        return &keys[i % count];
    }
    return &keys[-i];
}

struct HermitePathData {
    // Unused: on a path, the name of its trkefx entry (ReadEntry); on a drone object, the pool it joins.
    char name[0x10];       // offset 0x0
    HermiteKey keys[48];   // offset 0x10
    s32 count;             // offset 0x6D0

    // Unused looping path. Callers add the key count first, so a step back from key 0 does not go negative.
    HermiteKey* Loop(int i) { return &keys[i % count]; }
    // Unused Hermite lookup. Mirrors the second span of keys, wraps later indices and uses -i for a negative index.
    HermiteKey* Ping(int i) { return PingK(keys, count, i); }
    // Returns &keys[i] when i is in 0..count - 1, or null otherwise.
    HermiteKey* Clamp(int i) {
        if (i >= 0 && i < count) {
            return &keys[i];
        }
        return 0;
    }
};

// A Hermite path entry of the handler (0x24).
struct HermiteEntry {
    HermitePathData* data;  // offset 0x0
    char name[0x10];        // offset 0x4 (pool name)
    // Unused: when drones go out, once at start ("init", Apply) or on the timer ("interval", Update).
    u16 start;              // offset 0x14
    // Unused: at the path's end, "loop", "reverse" or "restock" (the drone goes back to its pool).
    u16 finish;             // offset 0x16
    // Unused: for "interval" paths, seconds between drones, random from intervalMin to intervalMax.
    f32 intervalMin;        // offset 0x18
    f32 intervalMax;        // offset 0x1C
    // Unused: seconds left until the next drone on an "interval" path.
    f32 timer;              // offset 0x20
};

// A drone moving along a linear path (0x40).
struct LinearDrone {
    // Unused without track.grf. Starts a linear drone with null name and path pointers.
    LinearDrone(void) {
        name = 0;
        path = 0;
    }
    ~LinearDrone(void);
    void Init(const TObj* track_obj, LinearPathData* drone_data);
    void Update(f32 dt);
    void Draw(void);
    void Start(LinearPathData* path_data);
    void Advance(f32 dt);

    // Unused: the pool the drone belongs to; Restock finds it by this.
    const char* name;       // offset 0x0
    // Unused: path being followed; NULL while the drone waits in its pool.
    const LinearPathData* path;   // offset 0x4
    s32 model;              // offset 0x8
    ValMatrix frame;           // offset 0xC
    // Unused: key the current segment starts at; -1 until Start.
    s32 seg;                // offset 0x3C
};

// A drone moving along a Hermite path (0x70).
struct HermiteDrone {
public:
    HermitePathData* PathData(void);
public:
    // Unused without track.grf. Starts a Hermite drone with null name and path entry pointers.
    HermiteDrone(void) {
        name = 0;
        entry = 0;
    }
    ~HermiteDrone(void);
    void Init(const TObj* track_obj, HermitePathData* drone_data);
    void Update(f32 dt);
    void Draw(void);
    void Start(const HermiteEntry* path_entry);
    void Curve(const HermiteKey* k0, const HermiteKey* k1, const HermiteKey* k2, const HermiteKey* k3, f32 u);
    void Turn(f32 u);
    void UpdateLoop(f32 dt);
    void UpdateReverse(f32 dt);
    void UpdateRestock(f32 dt);

    const char* name;     // offset 0x0
    // Unused: path entry being followed; NULL while the drone waits in its pool.
    const HermiteEntry* entry;  // offset 0x4
    // Unused: the track object's model, taken by Init.
    s32 model;            // offset 0x8
    ValMatrix frame;         // offset 0xC
    // Unused: current segment's first key (up to 2 * count - 1 on "reverse" paths); -1 when not out.
    s32 seg;              // offset 0x3C
    // Unused: seconds into the current segment.
    f32 t;                // offset 0x40
    // Unused: rotations at the start and end of the current segment; Turn slerps from q0 to q1.
    Quat q0;              // offset 0x44
    Quat q1;              // offset 0x54
    // Unused: light scales of the keys at the start and end of the current segment.
    f32 lightScale0;      // offset 0x64
    f32 lightScale1;      // offset 0x68
    // Unused: blend of lightScale0 and lightScale1, which Draw applies to the model.
    f32 lightScale;       // offset 0x6C
};


// Linear and Hermite drones share these templates.
// A named pool of drones.
template <class D, int N> struct DronePool {
    // Unused: name shared by the drones in the pool, up to 15 characters; Find matches it ignoring case.
    char name[0x10];
    // Unused: drones waiting to go out: Take picks one at random.
    D* unused[N];
    // Unused: drones that are out: the pool updates and draws these.
    D* inUse[N];
    s32 unusedCount;
    s32 inUseCount;
};

template <class D, class E, int N> struct DronePools {
    typedef DronePool<D, N> PoolT;
    DronePools(void);
    ~DronePools(void);
    void Update(f32 dt);
    void Draw(void);
    void Add(D* d);
    void InitPool(PoolT* p, const char* n);
    // Finds the first pool with a matching name for Restock, Take and Add, ignoring case.
    PoolT* Find(const char* name) {
        for (int i = 0; i < count; i++) {
            if (strcasecmp(name, pools[i].name) == 0) {
                return &pools[i];
            }
        }
        return 0;
    }
    void UpdatePool(PoolT* p, f32 dt);
    void DrawPool(PoolT* p);
    static void Take(E* e);
    static void Restock(D* d);

    // Unused: one pool per drone name, 8 at most (Add panics past that).
    PoolT pools[8];
    s32 count;
    static DronePools* sInst;
};

template <class D, class P, class PL, int M> class DroneMan : public TrackInst {
public:
    // Unused drone manager. Starts with no occupied slots in the fixed array of 64 linear or 32 Hermite drones.
    DroneMan(void) : count(0) {}
    // Unused manager destructor. Member destruction releases the pool singleton reference and destroys the drone array.
    virtual ~DroneMan(void) {}
    virtual void Update(MList* ctx);
    virtual int DrawPass(void);
    // Unused drone draw slot. Ignores the scene argument and draws only the active drones in each pool.
    virtual void Draw(MList* ctx) { pools.Draw(); }
    void AddDrone(TObj* o, P* d);

    // Unused: every drone added, waiting or out; AddDrone panics when the array is full.
    D drones[M];
    s32 count;
    PL pools;
};

typedef DronePools<LinearDrone, LinearPathData, 16> LinearPools;
typedef DronePools<HermiteDrone, HermiteEntry, 8> HermitePools;
typedef DroneMan<LinearDrone, LinearPathData, LinearPools, 64> LinearDroneMan;
typedef DroneMan<HermiteDrone, HermitePathData, HermitePools, 32> HermiteDroneMan;
struct LinearPathSlot {
    LinearPathData* data;        // offset 0x0
    // Unused: seconds until the path sends out its next drone.
    f32 timer;             // offset 0x4
};

class LinearPathTMH : public TrackMod {
public:
    LinearPathTMH(void);
    virtual void Swap(TObj* track_obj);
    virtual void Init(TObj* track_obj);
    virtual void Update(void);
    virtual void Draw(TObj* list);

    LinearPathSlot paths[6];  // offset 0x4
    s32 count;                // offset 0x34
};

class HermitePathTMH : public TrackMod {
public:
    HermitePathTMH(void);
    virtual ~HermitePathTMH(void);
    virtual void Swap(TObj* track_obj);
    virtual void Init(TObj* track_obj);
    virtual void Apply(void);
    virtual void Update(void);
    // Unused Hermite path handler draws nothing. It would start drones at setup or when a timer drops below zero.
    virtual void Draw(TObj* list) {}
    void ReadEntry(HermiteEntry* e);

    HermiteEntry paths[4];  // offset 0x4
    s32 count;              // offset 0x94
};

template <class MAN, class P> class DroneTMH : public TrackMod {
public:
    // Unused drone handler. Leaves the manager null until the first object is added to the scene.
    DroneTMH(void) { man = 0; }
    virtual ~DroneTMH(void);
    virtual void Swap(TObj* o);
    virtual void Init(TObj* o);
    virtual void Update(void);
    virtual void Draw(TObj* list);
    virtual void Add(MList* scene, const TObj* o, s32 id);

    // Unused: NULL until Add gets the first drone object; the scene owns it after that.
    MAN* man;
};

typedef DroneTMH<LinearDroneMan, LinearPathData> LinearDroneTMH;
typedef DroneTMH<HermiteDroneMan, HermitePathData> HermiteDroneTMH;




template <> LinearPools* LinearPools::sInst = 0;
template <> HermitePools* HermitePools::sInst = 0;



// Unused GRAF factory for the linear path handler, which can register six paths with randomized starting timers.
TrackMod* CreateLinearPathTMH(void) { return new ("LinearPathTMH") LinearPathTMH; }

// Unused Linear Drone factory. It would create the handler and defer its 64-slot manager until Add.
TrackMod* CreateLinearDroneTMH(void) { return new ("LinearDroneTMH") LinearDroneTMH; }

// Unused GRAF factory. The Hermite path handler would start with four empty entry slots.
TrackMod* CreateHermitePathTMH(void) { return new ("HermitePathTMH") HermitePathTMH; }

// Unused Hermite drone factory. The first scene addition would allocate its 32-slot manager.
TrackMod* CreateHermiteDroneTMH(void) { return new ("HermiteDroneTMH") HermiteDroneTMH; }

// Unused linear drone destructor. Does not free the model handle or name borrowed from track data.
LinearDrone::~LinearDrone(void) {}

// DroneMan::AddDrone sets the name, model and identity frame here. The path
// starts null and the segment starts at -1.
void LinearDrone::Init(const TObj* track_obj, LinearPathData* drone_data) {
    name = drone_data->name;
    path = 0;
    model = track_obj->model;
    frame.Identity();
    seg = -1;
}

// Advances the drone only while a path is assigned. Reaching the end returns it to the pool.
void LinearDrone::Update(f32 dt) {
    if (path) {
        Advance(dt);
    }
}

// Draws the whole model at the drone's current frame only while it has a path.
void LinearDrone::Draw(void) {
    if (path) {
        DrawWholeModel(model, &frame);
    }
}

// Sets path to path_data, seg to 0, resets frame to identity and places frame.pos at keys[0].pos.
void LinearDrone::Start(LinearPathData* path_data) {
    path = path_data;
    seg = 0;
    frame.Identity();
    frame.pos = path_data->keys[0].pos;
}




// Moves the drone along segment seg by dt at a speed lerped from the key's speed0 to speed1, carrying over into the
// next segment, or restocking itself after the last; then orients it along the path.
void LinearDrone::Advance(f32 dt) {
    const LinearKey* p0 = &path->keys[seg];
    const LinearKey* p1 = &path->keys[seg] + 1;
    ValVec3 d;
    SubtractVec3(&d, p1->pos, p0->pos);
    f32 inv = 1.0f / PSVECMag(&d);
    f32 s = inv * PSVECDistance(&frame.pos, &p0->pos);
    f32 step = inv * (dt * Lerp(p0->speed0, p0->speed1, s));
    ValVec3 next_pos;
    AddScaledVec3(&next_pos, frame.pos, d, step);
    ValVec3 rem;
    SubtractVec3(&rem, p1->pos, next_pos);
    // Advance along the current segment; on reaching its end, carry the rest onto the next segment, or restock at the
    // path end.
    if (PSVECDotProduct(&d, &rem) <= 0.0f) {
        seg++;
        if (seg >= path->count - 1) {
            LinearPools::Restock(this);
            path = 0;
            return;
        }
        p0 = p1;
        p1 = &path->keys[seg] + 1;
        SubtractVec3(&d, p1->pos, p0->pos);
        inv = 1.0f / PSVECMag(&d);
        f32 over = inv * PSVECMag(&rem);
        AddScaledVec3(&frame.pos, p0->pos, d, over);
    } else {
        frame.pos = next_pos;
    }
    // The side (x) vector is lerped between the segment's two keys and forward (z) turns toward the next segment's
    // direction when one follows (else the key's side vector and this segment's direction); up (y) is then z cross x.
    if (seg + 2 < path->count) {
        const ValVec3* p2 = &path->keys[seg + 2].pos;
        ValVec3 d2;
        SubtractVec3(&d2, *p2, p1->pos);
        f32 u = inv * PSVECDistance(&frame.pos, &p0->pos);
        ValVec3 side;
        side.Set(Lerp(p0->side.x, p1->side.x, u), Lerp(p0->side.y, p1->side.y, u), Lerp(p0->side.z, p1->side.z, u));
        frame.rot.x = side;
        ValVec3 dir;
        dir.Set(Lerp(d.x, d2.x, u), Lerp(d.y, d2.y, u), Lerp(d.z, d2.z, u));
        frame.rot.z = dir;
        PSVECNormalize(&frame.rot.z, &frame.rot.z);
    } else {
        frame.rot.x = p0->side;
        ScaleVector(&frame.rot.z, d, inv);
    }
    PSVECCrossProduct(&frame.rot.z, &frame.rot.x, &frame.rot.y);
}

// Unused Hermite drone destructor. Adds no cleanup for the track model or borrowed path entry.
HermiteDrone::~HermiteDrone(void) {}

// Sets up a Hermite drone for AddDrone with its path name and model,
// an identity frame and segment -1.
void HermiteDrone::Init(const TObj* track_obj, HermitePathData* drone_data) {
    name = drone_data->name;
    entry = 0;
    model = track_obj->model;
    frame.Identity();
    seg = -1;
    t = 0.0f;
}

// HermiteEntry::start and ::finish, read from the trkefx entry by name ("init"/"interval",
// "loop"/"reverse"/"restock").
enum DroneStart {
    kDroneStartInit = 0,
    kDroneStartInterval = 1
};

enum DroneFinish {
    kDroneFinishLoop = 0,
    kDroneFinishReverse = 1,
    kDroneFinishRestock = 2
};

// Moves the drone by dt while it is out (entry set), by its entry's finish: UpdateLoop, UpdateReverse or UpdateRestock.
void HermiteDrone::Update(f32 dt) {
    if (!entry) {
        return;
    }
    switch (entry->finish) {
    case kDroneFinishLoop:
        UpdateLoop(dt);
        break;
    case kDroneFinishReverse:
        UpdateReverse(dt);
        break;
    case kDroneFinishRestock:
        UpdateRestock(dt);
        break;
    default:
        GamePanic("path: unknown end behavior %d", entry->finish);
        break;
    }
}

// DronePools::DrawPool draws only with an entry and restores the previous
// light scale after drawing the whole model.
void HermiteDrone::Draw(void) {
    if (entry) {
        f32 old = SetRenderLightScale(lightScale);
        DrawWholeModel(model, &frame);
        SetRenderLightScale(old);
    }
}

// Unused: would start a spare scenery model at the first point of a curved route, facing the direction
// specified there. The first segment would start at time zero with the first two points' rotations and
// brightness levels ready to blend. No course supplies the track.grf file needed for these routes.
void HermiteDrone::Start(const HermiteEntry* path_entry) {
    entry = path_entry;
    HermitePathData* path_data = path_entry->data;
    seg = 0;
    t = 0.0f;
    q0 = path_data->keys[0].rot;
    q1 = path_data->keys[1].rot;
    lightScale0 = path_data->keys[0].lightScale;
    lightScale1 = path_data->keys[1].lightScale;
    lightScale = lightScale0;
    frame.pos = path_data->keys[0].pos;
    WriteQuaternionMatrix(frame.rot, &path_data->keys[0].rot);
}

// UpdateLoop, UpdateReverse and UpdateRestock use this Hermite segment for
// the drone position. Missing outer keys use the segment delta for tangents.
void HermiteDrone::Curve(const HermiteKey* k0, const HermiteKey* k1, const HermiteKey* k2, const HermiteKey* k3,
                         f32 u) {
    ValVec3 m0;
    ValVec3 m1;
    if (k0) {
        SubtractVec3(&m0, k2->pos, k0->pos);
    } else {
        SubtractVec3(&m0, k2->pos, k1->pos);
    }
    if (k3) {
        SubtractVec3(&m1, k3->pos, k1->pos);
    } else {
        SubtractVec3(&m1, k2->pos, k1->pos);
    }
    f32 u2 = Sq(u);
    f32 u3 = u * u2;
    ValVec3 a;
    ScaleVector(&a, k1->pos, 2.0f * u3 - 3.0f * u2 + 1.0f);
    AddScaledVec3(&a, a, m0, 0.5f * (u3 - 2.0f * u2 + u));
    AddScaledVec3(&a, a, m1, 0.5f * (u3 - u2));
    AddScaledVec3(&frame.pos, a, k2->pos, -2.0f * u3 + 3.0f * u2);
}

// Sets the frame rotation from the spherical interpolation of q0 and q1 at u.
void HermiteDrone::Turn(f32 u) {
    Quat q;
    QuatSlerp(&q, &q0, &q1, u);
    WriteQuaternionMatrix(frame.rot, &q);
}

// Path resource shared by looping and reversing traversal.
inline HermitePathData* HermiteDrone::PathData(void) {
    return entry->data;
}

// Moves a looping drone by dt: steps seg on (wrapping at count) when the key's rate takes u to 1, then sets the
// position on the Hermite curve around seg, the rotation slerped from q0 to q1 and lightScale lerped.
void HermiteDrone::UpdateLoop(f32 dt) {
    HermitePathData* data = PathData();
    HermiteKey* k = data->Loop(data->count + seg);
    f32 next_time = t + dt;
    f32 u = k->rate * next_time;
    if (u < 1.0f) {
        t = next_time;
    } else {
        t = t + (dt - 1.0f / k->rate);
        u = u - 1.0f;
        seg = (seg + 1) % data->count;
        k = entry->data->Loop(entry->data->count + seg);
        q0 = q1;
        lightScale0 = lightScale1;
        HermitePathData* rotPath = entry->data;
        q1 = rotPath->Loop(rotPath->count + (seg + 1))->rot;
        HermitePathData* speedPath = entry->data;
        lightScale1 = speedPath->Loop(speedPath->count + (seg + 1))->lightScale;
    }
    HermitePathData* path_data = entry->data;
    HermiteKey* keys = path_data->keys;
    int count = path_data->count;
    int n = count + seg;
    Curve(&keys[(n - 1) % count], k, &keys[(n + 1) % count], &keys[(n + 2) % count], u);
    Turn(u);
    lightScale = Lerp(lightScale0, lightScale1, u);
}

// As UpdateLoop for a path run forward then back (seg wrapping at 2 * count): rotations on the way back are turned by
// M_PI about y, and at each end the drone turns in place.
void HermiteDrone::UpdateReverse(f32 dt) {
    HermitePathData* path_data = PathData();
    HermiteKey* k = path_data->Ping(seg);
    f32 u = k->rate * (t + dt);
    if (u < 1.0f) {
        t = t + dt;
    } else {
        t = t + (dt - 1.0f / k->rate);
        u = u - 1.0f;
        seg = (seg + 1) % (path_data->count * 2);
        k = PathData()->Ping(seg);
        q0 = q1;
        lightScale0 = lightScale1;
        q1 = PathData()->Ping(seg + 1)->rot;
        lightScale1 = PathData()->Ping(seg + 1)->lightScale;
        int next = seg + 1;
        if (next >= path_data->count && next < path_data->count * 2) {
            Mtx33 m;
            Mtx33 r;
            WriteQuaternionMatrix(m, &q1);
            r.SetRotY(M_PI);
            Mat3Mul(&m, &r, &m);
            MtxToQuat(m, &q1);
        }
    }
    if (path_data->count - 1 != seg % path_data->count) {
        // The previous key, picked as Ping does; the key array is kept for the next two.
        int i = seg - 1;
        // The path is fetched again, as in its sibling update functions.
        HermitePathData* curve_path = entry->data;
        HermiteKey* keys;
        int count = curve_path->count;
        HermiteKey* previous;
        if (i >= count && i < count * 2) {
            keys = curve_path->keys;
            previous = &keys[count * 2 - i - 1];
        } else if (i >= 0) {
            keys = curve_path->keys;
            previous = &keys[i % count];
        } else {
            keys = curve_path->keys;
            previous = &keys[-i];
        }
        Curve(previous, k, PingK(keys, count, seg + 1), PingK(keys, count, seg + 2), u);
    }
    Turn(u);
    lightScale = Lerp(lightScale0, lightScale1, u);
}


// As UpdateLoop for a path run once: when the last span ends (seg + 2 not below count), returns the drone to its pool
// (Restock) and clears entry.
void HermiteDrone::UpdateRestock(f32 dt) {
    HermiteKey* k = entry->data->Clamp(seg);
    f32 next_time;
    f32 priorTime = t;
    next_time = priorTime + dt;
    f32 u = k->rate * next_time;
    if (u < 1.0f) {
        t = next_time;
    } else if (seg + 2 < entry->data->count) {
        t = priorTime + (dt - 1.0f / k->rate);
        u = u - 1.0f;
        seg++;
        k = entry->data->Clamp(seg);
        q0 = q1;
        lightScale0 = lightScale1;
        q1 = entry->data->Clamp(seg + 1)->rot;
        lightScale1 = entry->data->Clamp(seg + 1)->lightScale;
    } else {
        HermitePools::Restock(this);
        entry = 0;
        seg = -1;
        return;
    }
    HermitePathData* path_data = entry->data;
    int currentSegment = seg;
    int prev = currentSegment - 1;
    Curve(path_data->Clamp(prev), k, path_data->Clamp(currentSegment + 1), path_data->Clamp(currentSegment + 2), u);
    Turn(u);
    lightScale = Lerp(lightScale0, lightScale1, u);
}

// Unused without track.grf. Zeros all six linear path slots and starts the path count at zero.
LinearPathTMH::LinearPathTMH(void) {
    memset(paths, 0, sizeof(paths));
    count = 0;
}

// Swaps the linear path name, key vectors, count and interval limits for fixup_display_list.
void LinearPathTMH::Swap(TObj* track_obj) {
    LinearPathData* path_data = (LinearPathData*)track_obj->Data();
    SwapBytes16((u8*)path_data->name);
    SwapVectorPairs((u8*)path_data->keys, 32);
    SwapWord(&path_data->count);
    SwapWord(&path_data->intervalMin);
    SwapWord(&path_data->intervalMax);
}

// Adds a linear path object (6 at most, else a panic) with its timer at a random intervalMin to intervalMax, which
// Update counts down to send out a drone.
void LinearPathTMH::Init(TObj* track_obj) {
    LinearPathData* path_data = (LinearPathData*)track_obj->Data();
    if (count >= 6) {
        GamePanic("exceeded limit of %d paths", 6);
    }
    f32 lo = path_data->intervalMin;
    f32 hi = path_data->intervalMax;
    paths[count].data = path_data;
    paths[count].timer = GetRandomFloatInRange(0, lo, hi);
    count++;
}

// Unless the world frame time is 0, counts each path's timer down by it; when a timer runs out a drone is taken from
// the path's pool (only if the pool has one free) and the timer is set to a random time between the path's
// intervalMin and intervalMax.
void LinearPathTMH::Update(void) {
    f32 dt = GetWorldFrameTime();
    if ((f32)__fabs(dt) <= FLT_EPSILON) {
        return;
    }
    LinearPathSlot* path_slot = paths;
    for (int i = 0; i < count; path_slot++, i++) {
        if ((path_slot->timer = path_slot->timer - dt) <= 0.0f) {
            LinearPools::Take(path_slot->data);
            path_slot->timer = GetRandomFloatInRange(0, path_slot->data->intervalMin, path_slot->data->intervalMax);
        }
    }
}

// Never called: graf draws only the Sky and Sun handlers (3 and 6).
void LinearPathTMH::Draw(TObj* list) { DrawModels(list); }

// Unused Hermite path handler starts with no entries. Init would fill four slots in order and panic on a fifth.
HermitePathTMH::HermitePathTMH(void) { count = 0; }

// On Wii, reverses the 16-byte name and byte-swaps each word in all 48 Hermite keys and the count.
void HermitePathTMH::Swap(TObj* track_obj) {
    HermitePathData* path_data = (HermitePathData*)track_obj->Data();
    SwapBytes16((u8*)path_data->name);
    SwapVectorPairs((u8*)path_data->keys, 72);
    SwapWord(&path_data->count);
}

// Adds a Hermite path object (4 at most, else a panic) and reads its trkefx entry's settings (ReadEntry).
void HermitePathTMH::Init(TObj* track_obj) {
    HermitePathData* path_data = (HermitePathData*)track_obj->Data();
    if (count >= 4) {
        GamePanic("path: exceeded hermite path limit");
    }
    HermiteEntry* path_entry = &paths[count];
    path_entry->data = path_data;
    ReadEntry(path_entry);
    count++;
}


// At StartModelHandlers, requests a drone for each Hermite path marked to start at initialization.
void HermitePathTMH::Apply(void) {
    HermiteEntry* path_entry = paths;
    for (int i = 0; i < count; path_entry++, i++) {
        if (path_entry->start == kDroneStartInit) {
            HermitePools::Take(path_entry);
        }
    }
}

// For each path that starts "interval": counts its timer down by the world frame time and, below 0, sends out a
// drone from its pool (Take, when one is free) and sets the timer to a random intervalMin to intervalMax.
void HermitePathTMH::Update(void) {
    HermiteEntry* path_entry = paths;
    for (int i = 0; i < count; path_entry++, i++) {
        if (path_entry->start == kDroneStartInterval) {
            if ((path_entry->timer = path_entry->timer - GetWorldFrameTime()) < 0.0f) {
                HermitePools::Take(path_entry);
                path_entry->timer = GetRandomFloatInRange(0, path_entry->intervalMin, path_entry->intervalMax);
            }
        }
    }
}

// Fills e from the trkefx entry named by its path data's name (panics without one): "pool", "start" (init, interval),
// "finish" (loop, reverse, restock) and, for interval, "interval_min"/"interval_max" with timer 0.
void HermitePathTMH::ReadEntry(HermiteEntry* e) {
    const char* starts = "init\0interval";
    const char* finishes = "loop\0reverse\0restock";
    ValueNode* node = FindTrackEffectNode(e->data->name);
    if (!node) {
        GamePanic("path: hermite paths must have an entry in some trkefx file");
    }
    strncpy(e->name, node->GetValue("pool"), 0x10);
    e->name[15] = 0;
    e->start = node->GetEnum("start", starts);
    e->finish = node->GetEnum("finish", finishes);
    if (e->start == kDroneStartInterval) {
        e->intervalMin = node->GetFloat("interval_min");
        e->intervalMax = node->GetFloat("interval_max");
        e->timer = 0.0f;
    }
}

// Unused Hermite path teardown. The four entries are inline and their path data belongs to the track.
HermitePathTMH::~HermitePathTMH(void) {}

// Moves the drone from its pool's inUse list (order kept) to unused; panics when the pool or the drone is not found.
template <class D, class E, int N> void DronePools<D, E, N>::Restock(D* drone) {
    PoolT* pool = sInst->Find(drone->name);
    if (!pool) {
        GamePanic("path: restocking object with invalid pool %s", drone->name);
    }
    int i;
    int n = pool->inUseCount;
    for (i = 0; i < n; i++) {
        if (pool->inUse[i] == drone) {
            break;
        }
    }
    if (i >= n) {
        GamePanic("path: object mismatch; in_use=%d, unused=%d", n, pool->unusedCount);
    }
    for (int j = i + 1; j < pool->inUseCount; j++) {
        pool->inUse[j - 1] = pool->inUse[j];
    }
    pool->inUseCount--;
    pool->unused[pool->unusedCount++] = drone;
}

// Sends out a random free drone of data's pool (found by name; no such pool panics): calls its Start(data) and moves
// it to inUse. Does nothing when none is free.
template <class D, class E, int N> void DronePools<D, E, N>::Take(E* data) {
    PoolT* pool = sInst->Find(data->name);
    if (!pool) {
        GamePanic("path: could not find pool %s", data->name);
    }
    if (pool->unusedCount > 0) {
        int r = RandomInt(0, pool->unusedCount);
        D* drone = pool->unused[r];
        for (r++; r < pool->unusedCount; r++) {
            pool->unused[r - 1] = pool->unused[r];
        }
        pool->unusedCount--;
        drone->Start(data);
        pool->inUse[pool->inUseCount++] = drone;
    }
}

// TrackMod::Link adds the drone to its manager, creating and attaching the manager on first use.
template <class MAN, class P> void DroneTMH<MAN, P>::Add(MList* scene, const TObj* track_obj, s32 id) {
    P* drone_data = (P*)track_obj->Data();
    if (!man) {
        man = new ("DroneManager") MAN;
        AddMListObject(scene, man);
    }
    man->AddDrone(const_cast<TObj*>(track_obj), drone_data);
}

// Unused: no US course has track.grf, so no drones appear. The scene list would ask the drone manager
// to draw moving scenery. The graph's only direct drawing calls are for Sky and Sun, so it would
// skip this drone handler even with a graph loaded.
template <class MAN, class P> void DroneTMH<MAN, P>::Draw(TObj* list) {
    if (man) {
        man->Draw(0);
    }
}

// Unused drone update hook does nothing. The scene manager would skip frame times within FLT_EPSILON of zero.
template <class MAN, class P> void DroneTMH<MAN, P>::Update(void) {}

// Unused without track.grf. Leaves the drone object alone before Link would add it to a manager.
template <class MAN, class P> void DroneTMH<MAN, P>::Init(TObj* o) {}

// Unused drone swap hook. Neither the linear nor the Hermite handler converts any object data here.
template <class MAN, class P> void DroneTMH<MAN, P>::Swap(TObj* o) {}

// The scene owns the manager (AddMListObject registers it), so the handler never deletes it.
static const bool kHandlerOwnsManager = false;

// Unused: no course supplies track.grf. The scene would own the drone manager, so destroying the drone
// handler would leave the manager for the scene to delete.
template <class MAN, class P> DroneTMH<MAN, P>::~DroneTMH(void) {
    if (kHandlerOwnsManager) {
        delete man;
    }
}

// Updates the pools by the world frame time (nothing when it is 0).
template <class D, class P, class PL, int M> void DroneMan<D, P, PL, M>::Update(MList* ctx) {
    f32 dt = GetWorldFrameTime();
    if (FAbs(dt) <= FLT_EPSILON) {
        return;
    }
    pools.Update(dt);
}

// Unused in shipped tracks. Assigns linear and Hermite drone managers to scene draw pass 3.
template <class D, class P, class PL, int M> int DroneMan<D, P, PL, M>::DrawPass(void) { return 3; }

// Checks capacity for DroneTMH::Add, then initializes the next drone and adds it to the pools.
template <class D, class P, class PL, int M> void DroneMan<D, P, PL, M>::AddDrone(TObj* track_obj, P* drone_data) {
    if (count >= M) {
        GamePanic("path: exceeded total drone limit");
    }
    drones[count].Init(track_obj, drone_data);
    pools.Add(&drones[count]);
    count++;
}

// Unused without track.grf. Registers this pool collection as the current instance and zeros its count.
template <class D, class E, int N> DronePools<D, E, N>::DronePools(void) {
    sInst = this;
    count = 0;
}

// Unused drone pool teardown. Clears the pointer that Take and Restock use for this pool type.
template <class D, class E, int N> DronePools<D, E, N>::~DronePools(void) { sInst = 0; }

// Updates each pool in sequence with the same time step.
template <class D, class E, int N> void DronePools<D, E, N>::Update(f32 dt) {
    for (int i = 0; i < count; i++) {
        UpdatePool(&pools[i], dt);
    }
}

// Visits the pools in order and draws from each pool's in-use list.
template <class D, class E, int N> void DronePools<D, E, N>::Draw(void) {
    for (int i = 0; i < count; i++) {
        DrawPool(&pools[i]);
    }
}

// Adds drone as free to the pool named drone->name, making that pool when new (8 pools, N drones each, else a panic).
template <class D, class E, int N> void DronePools<D, E, N>::Add(D* drone) {
    PoolT* pool = Find(drone->name);
    if (!pool) {
        if (count >= 8) {
            GamePanic("path: exceeded pool limit (%d)", 8);
        }
        pool = &pools[count];
        InitPool(pool, drone->name);
        count++;
    }
    if (pool->unusedCount + 1 > N) {
        GamePanic("path: exceeded pool_object limit of %d", N);
    }
    pool->unused[pool->unusedCount++] = drone;
}

// Copies up to 16 bytes of n into pool->name, NUL-terminates byte 15, and clears unusedCount and inUseCount.
template <class D, class E, int N> void DronePools<D, E, N>::InitPool(PoolT* pool, const char* n) {
    strncpy(pool->name, n, 0x10);
    pool->name[15] = 0;
    pool->unusedCount = 0;
    pool->inUseCount = 0;
}

// Updates in-use drones in order. Restocking during an update can skip the drone shifted into that slot.
template <class D, class E, int N> void DronePools<D, E, N>::UpdatePool(PoolT* pool, f32 dt) {
    for (int i = 0; i < pool->inUseCount; i++) {
        pool->inUse[i]->Update(dt);
    }
}

// Calls Draw on each in-use drone, leaving the path or entry check to the drone.
template <class D, class E, int N> void DronePools<D, E, N>::DrawPool(PoolT* pool) {
    for (int i = 0; i < pool->inUseCount; i++) {
        pool->inUse[i]->Draw();
    }
}
