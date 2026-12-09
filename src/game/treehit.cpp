// Tree hits (0x802C110C-0x802C2074): track trees are registered per tree class (from the class's config:
// "no_wobble", a "drop_model" with its "count" and "drop_hit" height, and up to eight "efx_event_id%d"
// events). When a car hits a tree the tree wobbles (one of eight shake slots tilts its matrix with a damped
// sine for two seconds), the class's dropped models are thrown out with random velocity and spin, and the
// events are posted; knocked-over trees are moved below the world and restored on reset. Names are guesses
// apart from the strings.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/rmtx.h"
#include "game/math_types.h"
#include "game/strcopy.h"

extern "C" {
void* memset(void* p, int c, u32 n);
int strcmp(const char* a, const char* b);
double sin(double x);
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
int SafeSprintf(char* buf, int n, const char* fmt, ...);  // snprintf
f32 GetRandomFloatInRange(int seed, f32 lo, f32 hi);                // random float
s32 AllocObjectHandles(int n);
void AppendPhysEvent(int type, const void* data, int size);   // post event
}

void* operator new[](size_t size, const char* tag);
void operator delete[](void* p);

// A plain copy of a tree matrix (copied as words).
struct TMtxRaw {
    s32 w[12];
};

extern "C" {
void ApplyEulerAngles(RMat33* out, const RVec3* axis);  // rotation from axis * angle
void SetTreeShadowOn(RMtx* tree, int a);
}

extern "C" CarBody* GetRaceCarRec(int car);

class TreeObj {
public:
    virtual ValueNode* Config(void);  // 0x8
    virtual void vf0C(void);
    virtual void vf10(void);
    virtual void vf14(void);
    virtual void Hide(int a);  // 0x18
    virtual void vf1C(void);
    virtual s32 Type(void);    // 0x20
    virtual u8* Handle(void);  // 0x24
    virtual void Throw(const RMtx* m, const RVec3* vel, const RVec3* spin);  // 0x28
};

extern "C" void PlaceObjectWithLift(const char* model, const RMtx* m, ValueNode* cfg);

// A tree class (0x60).
struct TreeClass {
    s32 first;           // offset 0x0
    s32 last;            // offset 0x4
    char name[0x20];     // offset 0x8
    bool wobble;         // offset 0x28
    f32 dropHit;         // offset 0x2C
    ValueNode* cfg;      // offset 0x30
    TreeObj** drops;     // offset 0x34
    s32 maxDrops;        // offset 0x38
    s32 nDrops;          // offset 0x3C
    s32 events[8];       // offset 0x40
};

// A wobbling tree (0x48).
struct Shake {
    Shake(void) {}
    s32 index;   // offset 0x0
    RMtx* tree;  // offset 0x4
    RMtx mtx;    // offset 0x8
    RVec3 axis;   // offset 0x38
    f32 start;   // offset 0x44
};

struct LastHit {
    s32 id;    // offset 0x0
    f32 time;  // offset 0x4
};

struct TreeEvent {
    RVec3 pos;  // offset 0x0
    RVec3 vel;  // offset 0xC
    s16 hint;  // offset 0x18
    s32 id;    // offset 0x1C
};


s32 gTreeClassCount;      // classes
s32 gTreeCount;      // trees
RMtx** gTreesById;   // trees by id
s32 gNextTreeShake;      // next shake slot
f32 gTreeShakeTime;      // time
s32 gTreeHandleBase = -10000;  // handle base
TreeClass gTreeClasses[16];
Shake gTreeShakes[8];
LastHit gLastTreeHits[8];

class IHitListener {
public:
    virtual void Added(void) = 0;
    virtual void Removed(void) = 0;
    virtual void Hit(TreeObj* o, int car) = 0;
};

// Same class as betarace's/actseq's IPickupListener (AddRaceListener registers it): retail's vptr store points at
// betarace's weak copy of the table, so the name must match for the linker to fold ours into it.
class IPickupListener {
public:
    virtual void Added(TreeObj* o) = 0;
    virtual void Gone(void) = 0;
    virtual void Changed(void) = 0;
    virtual void Hit(void) = 0;
};

extern "C" {
void AddCarListener(IHitListener* l);
void RemoveCarListener(IHitListener* l);
void AddRaceListener(IPickupListener* l);
void RemoveRaceListener(IPickupListener* l);
TreeClass* FindTreeClassById(int id);
void EndTreeShake(Shake* s);
Shake* GetNextTreeShake(void);
}

// Unnamed namespace: TreeHit's inline Added pools its "name" string with InitializeTreeObstacles's (retail has one copy).
namespace {

class TreeHit : public IHitListener, public IPickupListener {
public:
    virtual void Added(void) {}
    virtual void Removed(void) {}
    virtual void Hit(TreeObj* o, int car) {
        int id = o->Handle() - (u8*)gTreeHandleBase;
        if (id >= 0 && id < gTreeCount) {
            TreeClass* c = FindTreeClassById(id);
            RMtx** slot = &gTreesById[id];
            RMtx* t = *slot;
            if (t) {
                if (o->Type() == 1003) {
                    if (t->pos.y < -2000.0f) {
                        o->Hide(0);
                    }
                    return;
                }
                if (!(t->pos.y < -2000.0f)) {
                    f32 wait = 8.0f;
                    if (id != gLastTreeHits[car].id || gTreeShakeTime - gLastTreeHits[car].time > wait) {
                        if (c->wobble) {
                            Shake* s = GetNextTreeShake();
                            s->tree = t;
                            *slot = 0;
                            s->index = id;
                            s->mtx = *t;
                            s->start = gTreeShakeTime;
                            s->axis = RVec3(1.0f, 0.0f, 0.0f);
                        }
                        if (c->nDrops > 0) {
                            for (int i = 0; i < c->nDrops; i++) {
                                TreeObj* d = c->drops[i];
                                RMtx m;
                                RVec3& pos = m.pos;
                                pos = t->pos;
                                pos.x += GetRandomFloatInRange(4, -2.0f, 2.0f);
                                pos.z += GetRandomFloatInRange(4, -2.0f, 2.0f);
                                pos.y = pos.y + c->dropHit;
                                m.rot.x.x = 1.0f;
                                m.rot.x.y = 0.0f;
                                m.rot.x.z = 0.0f;
                                m.rot.y.x = 0.0f;
                                m.rot.y.y = 1.0f;
                                m.rot.y.z = 0.0f;
                                m.rot.z.x = 0.0f;
                                m.rot.z.y = 0.0f;
                                m.rot.z.z = 1.0f;
                                RVec3 vel(GetRandomFloatInRange(4, -2.0f, 2.0f), -3.0f + GetRandomFloatInRange(4, -2.0f, 2.0f),
                                         GetRandomFloatInRange(4, -2.0f, 2.0f));
                                RVec3 spin(GetRandomFloatInRange(4, -7.0f, 7.0f), GetRandomFloatInRange(4, -7.0f, 7.0f),
                                          GetRandomFloatInRange(4, -7.0f, 7.0f));
                                d->Throw(&m, &vel, &spin);
                            }
                        }
                    }
                    gLastTreeHits[car].id = id;
                    gLastTreeHits[car].time = gTreeShakeTime;
                }
            }
        }
    }
    virtual void Added(TreeObj* o) {
        ValueNode* n = o->Config();
        if (n) {
            TreeClass* c;
            const char* name = n->GetString("name", "");
            c = gTreeClasses;
            for (int i = 0; i < gTreeClassCount; c++, i++) {
                if (strcmp(name, c->name) == 0) {
                    c->drops[c->nDrops++] = o;
                }
            }
        }
    }
    virtual void Gone(void) {}
    virtual void Changed(void) {}
    virtual void Hit(void) {}
};

}  // namespace

TreeHit gTreeHitListener;

extern "C" {

TreeClass* FindTreeClassById(int id) {
    for (int i = 0; i < gTreeClassCount; i++) {
        TreeClass* c = &gTreeClasses[i];
        if (id >= c->first && id <= c->last) {
            return c;
        }
    }
    GamePanic("treehit: can't find class for tree %d", id);
    return 0;
}

void EndTreeShake(Shake* s) {
    if (s->tree) {
        *s->tree = s->mtx;
        gTreesById[s->index] = s->tree;
        s->tree = 0;
    }
}

Shake* GetNextTreeShake(void) {
    Shake* s = &gTreeShakes[gNextTreeShake];
    gNextTreeShake = (gNextTreeShake + 1) % 8;
    EndTreeShake(s);
    return s;
}

void ResetTreeHits(void);
void fn_802C1A08(void);

void InitializeTreeHitSystem(void) {
    gTreeCount = 0;
    gTreeClassCount = 0;
    gTreeHandleBase = AllocObjectHandles(8000);
    gTreeShakeTime = 0.0f;
    gTreesById = new ("treehittree") RMtx*[8000];
    AddCarListener(&gTreeHitListener);
    AddRaceListener(&gTreeHitListener);
    for (int i = 0; i < 16; i++) {
        memset(&gTreeClasses[i], 0, sizeof(TreeClass));
        SafeStrCopy(gTreeClasses[i].name, "???INVALID???", sizeof(gTreeClasses[i].name));
    }
    for (int i = 0; i < 8; i++) {
        memset(&gTreeShakes[i], 0, sizeof(Shake));
    }
    gNextTreeShake = 0;
    ResetTreeHits();
    fn_802C1A08();
}

void CleanUpTreeData(void) {
    RemoveCarListener(&gTreeHitListener);
    RemoveRaceListener(&gTreeHitListener);
    for (int i = 0; i < gTreeClassCount; i++) {
        TreeClass* c = &gTreeClasses[i];
        if (c->drops) {
            delete[] c->drops;
        }
    }
    delete[] gTreesById;
    gTreesById = 0;
    gTreeCount = 0;
    gTreeClassCount = 0;
}

int InitializeTreeClass(ValueNode* cfg) {
    int n = gTreeClassCount;
    TreeClass* c = &gTreeClasses[n];
    c->first = -1;
    gTreeClassCount++;
    c->wobble = 1;
    c->cfg = cfg;
    for (u32 i = 0; i < 8; i++) {
        if (cfg) {
            char key[0x20];
            SafeSprintf(key, sizeof(key), "efx_event_id%d", i + 1);
            c->events[i] = cfg->GetInt(key, -1);
        } else {
            c->events[i] = -1;
        }
    }
    return n;
}

u8* RegisterTreeHit(RMtx* t, int cls) {
    TreeClass* c = &gTreeClasses[cls];
    int id = gTreeCount++;
    gTreesById[id] = t;
    if (c->first < 0) {
        c->first = id;
        c->last = id;
    } else {
        c->last = id;
    }
    return (u8*)gTreeHandleBase + id;
}

void InitializeTreeObstacles(void) {
    TreeClass* c;
    int i;
    int n;
    const char* model;
    ValueNode* d;

    for (i = 0; i < gTreeClassCount; i++) {
        c = &gTreeClasses[i];
        c->wobble = !c->cfg->GetBool("no_wobble", 0);
        d = c->cfg->FindChild("drop_model");
        if (d) {
            c->dropHit = d->GetFloat("drop_hit");
            model = d->GetValue("model");
            n = d->GetIntValue("count");
            c->maxDrops = n;
            c->nDrops = 0;
            c->drops = new ("tc_obst") TreeObj*[c->maxDrops];
            memset(c->drops, 0, c->maxDrops * sizeof(TreeObj*));
            const char* name = c->cfg->GetValue("name");
            SafeStrCopy(c->name, name, sizeof(c->name));
            for (int j = 0; j < n; j++) {
                RMtx m;
                m.rot.x.x = 1.0f;
                m.rot.x.y = 0.0f;
                m.rot.x.z = 0.0f;
                m.rot.y.x = 0.0f;
                m.rot.y.y = 1.0f;
                m.rot.y.z = 0.0f;
                m.rot.z.x = 0.0f;
                m.rot.z.y = 0.0f;
                m.rot.z.z = 1.0f;
                RVec3& pos = m.pos;
                pos.x = 0.0f;
                pos.z = 0.0f;
                pos.y = -1000.0f;
                PlaceObjectWithLift(model, &m, c->cfg);
            }
        }
    }
}

void UpdateTreeShakeAnimations(f32 time) {
    gTreeShakeTime = time;
    for (int i = 0; i < 8; i++) {
        Shake* s = &gTreeShakes[i];
        if (s->tree) {
            f32 t = gTreeShakeTime - s->start;
            if (t >= -0.01f && t < 2.0f) {
                RMtx m = s->mtx;
                RMat33 r;
                RVec3 a;
                f32 w = (f32)sin(9.0f * MAX(t, 0.0f));
                f32 k = (1.0f - t / 2.0f) * (10.0f * 0.017453292f * w);
                a.x = s->axis.x * k;
                a.y = s->axis.y * k;
                a.z = s->axis.z * k;
                ApplyEulerAngles(&r, &a);
                Mat3Mul((Mat3*)&m, (const Mat3*)&m, (const Mat3*)&r);
                *s->tree = m;
            } else {
                EndTreeShake(s);
            }
        }
    }
}

void ResetTreeHits(void) {
    for (int i = 0; i < 8; i++) {
        gLastTreeHits[i].time = -1000.0f;
    }
    for (int i = 0; i < 8; i++) {
        EndTreeShake(&gTreeShakes[i]);
    }
    for (int i = 0; i < gTreeCount; i++) {
        if (gTreesById[i]->pos.y < -2000.0f) {
            gTreesById[i]->pos.y -= -9000.0f;
            SetTreeShadowOn(gTreesById[i], 1);
        }
    }
}

void fn_802C1A08(void) {}

static inline int ObjId(TreeObj* o) {
    return o->Handle() - (u8*)gTreeHandleBase;
}

void DestroyTree(TreeObj* o, int car) {
    Shake* s = gTreeShakes;
    for (int i = 0; i < 8; i++, s++) {
        int id = ObjId(o);
        if (s->tree && s->index == id) {
            EndTreeShake(s);
        }
    }
    int id = ObjId(o);
    if (id >= 0 && id < gTreeCount) {
        TreeClass* c = FindTreeClassById(id);
        RMtx** tbl = gTreesById;
        if (tbl[id]->pos.y > -2000.0f) {
            CarBody* r = GetRaceCarRec(car);
            TreeEvent ev;
            ev.vel = r->vel;
            ev.hint = r->hint[0];
            for (u32 j = 0; j < 8; j++) {
                if (c->events[j] >= 0) {
                    ev.pos = tbl[id]->pos;
                    ev.pos.y += 1.0f;
                    ev.id = c->events[j];
                    AppendPhysEvent(10, &ev, sizeof(ev));
                }
            }
            tbl[id]->pos.y += -9000.0f;
            o->Hide(0);
            SetTreeShadowOn(tbl[id], 0);
        }
    }
}

}  // extern "C"
