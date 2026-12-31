// Tree hits: what a truck touching a tree does, in every race (all modes, all 28 courses). tree.cpp makes one class per
// treeclass.val "dyno" and registers each placed tree (1082-3174 a course, room for 8000): its trunk tube (surface 115
// "tree", 116 "tree_fragile", or concrete: Finland's tree7, Fiji's 6 boulder classes) and, unless 116 or tree_run no, a
// wider tree-run tube (surface 1003: TREE RUN close calls, stunts.cpp) carry its handle: gTreeHandleBase (the first of
// 8000 negative trackobj handles) + its id (gTreesById index). Units: m, m/s, s, N s. Dead: InitializeTreeClass cfg 0.
// Felling (sphcoll): a truck over 15 mph whose closing hit on a trunk is 100 N s or more fells a 116 tree, or any
// 115/116 tree on turbo or in Crush; concrete never falls. DestroyTree posts its class's efx_event_id effects (message
// 10: track-effect particles and wood chunks, 1 m above the base), sinks the drawn tree 9000 m, hides its shadow
// and disables its trunk solid, so collision skips it (the solid stays put; message 12 matches no StaticOb). No model
// falls: it vanishes in the effects. The truck takes no damage; its tree-run tube goes off when next touched.
// A touch that does not fell (Hit; on the car's last-touched tree, only 8 s after its last touch) sways the tree (8 at
// a time: up to 10 degrees about the world x axis, 9 rad/s, fading over 2 s; not the 7 no_wobble concrete classes) and
// throws its drops, the same 3 bodies each time: Canada branches 10 m up (5 m for tree4), Fiji coconuts 12 m, up to 2 m
// off in x and z, falling 1-5 m/s, spun up to 7 rad/s. Once felled, touches do nothing; nor do paused ticks.
// ResetRacePhysics (start, restart, replay) ends sways, raises felled trees, enables all solids, puts drops back below.
// Talks to: tree, sphcoll, carlisten (betarace hears hits too), trackobj, obstacles, partemit, phystask, random.
#include "game/raceopts.h"
#include "game/faninfo.h"
#include "game/tree.h"
#include "game/mem.h"
#include <string.h>
#include "game/common.h"
#include "game/treehit.h"
#include "game/partemit.h"
#include "game/phystask.h"
#include "game/random.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/common.h"
#include "game/valmatrix_mul.h"
#include "game/math_types.h"
#include "game/body.h"
#include "game/strcopy.h"
#include "game/maxf.h"
#include <math.h>
#include "game/trackobj.h"
#include "game/vec3_inl.h"






// A tree class (0x60).
struct TreeClass {
    // Lowest tree id of the class; -1 until RegisterTreeHit gives it one.
    s32 first;           // offset 0x0
    // Highest tree id of the class.
    s32 last;            // offset 0x4
    // "name", set only for a class with a "drop_model"; "???INVALID???" before.
    char name[0x20];     // offset 0x8
    // Sway when touched, unless "no_wobble" (set by the 7 concrete classes, which never fall).
    bool wobble;         // offset 0x28
    // drop_model's "drop_hit": height above the tree's base where dropped bodies start (5, 10 or 12 on disc).
    f32 dropHit;         // offset 0x2C
    // The class's treeclass.val node.
    ValueNode* cfg;      // offset 0x30
    // Bodies made from drop_model, placed at y -1000 and collected by name in TreeHit::Added. They are do_ball
    // obstacles: thrown, they roll and settle (trucks can knock them) and stay until thrown again or reset.
    Body** drops;        // offset 0x34
    // drop_model's "count".
    s32 maxDrops;        // offset 0x38
    // Drop bodies collected so far (3 in each Canada class and in Fiji's tree1-tree4, none elsewhere); all thrown by a
    // non-felling touch.
    s32 nDrops;          // offset 0x3C
    // "efx_event_id1" to 8 (default -1); DestroyTree sends each one that is set.
    s32 events[8];       // offset 0x40
};

// A wobbling tree (0x48).
struct Shake {
    // Leaves the slot unset; InitializeTreeHitSystem zeroes all 8 gTreeShakes slots.
    Shake(void) {}
    // Tree id the shake is for; EndTreeShake puts tree back in gTreesById there.
    s32 index;   // offset 0x0
    // The shaking tree's matrix, out of gTreesById until the shake ends; null for a free slot.
    ValMatrix* tree;  // offset 0x4
    // The tree's matrix before the shake, put back when it ends.
    ValMatrix mtx;    // offset 0x8
    // Always x (1, 0, 0): the tilt axis.
    RVec3 axis;   // offset 0x38
    // gTreeShakeTime at the hit; the shake lasts 2 s.
    f32 start;   // offset 0x44
};

struct LastHit {
    // Tree id the car hit last; that tree shakes or drops again only 8 s after the car's latest hit on it.
    s32 id;    // offset 0x0
    // gTreeShakeTime of that hit; -1000 after ResetTreeHits.
    f32 time;  // offset 0x4
};


s32 gTreeClassCount;      // classes
s32 gTreeCount;      // trees
ValMatrix** gTreesById;   // trees by id
s32 gNextTreeShake;      // next shake slot
f32 gTreeShakeTime;      // time
s32 gTreeHandleBase = -10000;  // handle base
TreeClass gTreeClasses[16];
Shake gTreeShakes[8];
LastHit gLastTreeHits[kRaceCarSlots];

#include "game/carlisten.h"

TreeClass* FindTreeClassById(int id);
void EndTreeShake(Shake* shake);
Shake* GetNextTreeShake(void);

// Unnamed namespace: TreeHit's inline Added shares its "name" string with InitializeTreeObstacles.
namespace {

class TreeHit : public IHitListener, public IPickupListener {
public:
    // Does nothing; NotifyListenersObjectAdded calls it when a static collision object with a node is added.
    virtual void Added(SurfBody* unused_body) {}
    // Does nothing; NotifyListenersObjectRemoved calls it when a static collision object with a node is removed.
    virtual void Removed(SurfBody* unused_body) {}
    // Car touches of enabled solids with a node (StaticCollObject::OnCarHit, ProcessCarEvent) come here, and sphcoll's
    // re-sent felling touch (tree already sunk: no effect). Skips non-tree handles; a tree-run tube touch only disables
    // a felled tree's tube; else a tree not the car's last, or the same after over 8 s, sways and throws its drops (not
    // mid-sway). A light touch before the felling hit (an earlier tick, or another contact in the same one) still does.
    virtual void Hit(SurfBody* tree, int car, const RVec3* unused_impulse) {
        int id = tree->GetEventId() - gTreeHandleBase;
        if (id >= 0 && id < gTreeCount) {
            TreeClass* c = FindTreeClassById(id);
            ValMatrix** slot = &gTreesById[id];
            ValMatrix* t = *slot;
            if (t) {
                if (tree->GetSurface() == 1003) {
                    if (t->pos.y < -2000.0f) {
                        tree->SetEnabled(0);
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
                                Body* d = c->drops[i];
                                ValMatrix m;
                                RVec3& pos = m.pos;
                                pos = t->pos;
                                pos.x += GetRandomFloatInRange(4, -2.0f, 2.0f);
                                pos.z += GetRandomFloatInRange(4, -2.0f, 2.0f);
                                pos.y = pos.y + c->dropHit;
                                m.rot.Identity();
                                RVec3 vel(GetRandomFloatInRange(4, -2.0f, 2.0f),
                                          -3.0f + GetRandomFloatInRange(4, -2.0f, 2.0f),
                                          GetRandomFloatInRange(4, -2.0f, 2.0f));
                                RVec3 spin(GetRandomFloatInRange(4, -7.0f, 7.0f), GetRandomFloatInRange(4, -7.0f, 7.0f),
                                          GetRandomFloatInRange(4, -7.0f, 7.0f));
                                d->SetState(&m, vel, spin);
                            }
                        }
                    }
                    gLastTreeHits[car].id = id;
                    gLastTreeHits[car].time = gTreeShakeTime;
                }
            }
        }
    }
    // Race-listener callback via NotifyAllListeners; records any spawned body
    // whose descriptor name matches a TreeClass into that class's drops list.
    virtual void Added(Body* o) {
        ValueNode* n = o->Desc();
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
    // Does nothing; NotifyObstacleRemoved calls it when an obstacle body is removed.
    virtual void Removed(Body* unused_body) {}
    // Does nothing; NotifyObstacleHitByCar calls it when a car hits an obstacle body (trees use the SurfBody Hit).
    virtual void Hit(Body* unused_body, int unused_car) {}
    // Does nothing; NotifyObstacleImpulse calls it for an impulse on an obstacle body.
    virtual void Impulse(Body* unused_body, const RVec3* unused_point) {}
};

}  // namespace

TreeHit gTreeHitListener;

// Returns the tree class whose first to last id range holds id; panics with "treehit: can't find class for tree %d" if
// none does.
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

// If the shake has a tree, restores its matrix and entry in gTreesById, then clears the shake's tree pointer.
void EndTreeShake(Shake* shake) {
    if (shake->tree) {
        *shake->tree = shake->mtx;
        gTreesById[shake->index] = shake->tree;
        shake->tree = 0;
    }
}

// Takes the current shake slot, advances the index modulo 8 and ends any shake in the slot before returning it.
Shake* GetNextTreeShake(void) {
    Shake* s = &gTreeShakes[gNextTreeShake];
    gNextTreeShake = (gNextTreeShake + 1) % 8;
    EndTreeShake(s);
    return s;
}


// Zeroes the tree and class counts and gTreeShakeTime, takes 8000 object handles and an 8000-tree gTreesById, adds
// gTreeHitListener as car and race listener, clears the 16 classes ("???INVALID???") and 8 shakes, and resets the hits.
void InitializeTreeHitSystem(void) {
    gTreeCount = 0;
    gTreeClassCount = 0;
    gTreeHandleBase = AllocObjectHandles(8000);
    gTreeShakeTime = 0.0f;
    gTreesById = new ("treehittree") ValMatrix*[8000];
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
    ResetTreeHitState();
}

// Removes gTreeHitListener as car and race listener, frees the drops array of each class that has one, frees gTreesById
// and zeroes the tree and class counts. FreeTrees calls it.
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

// Adds the next entry of gTreeClasses with first -1, wobble 1 and config cfg, and reads its 8 events from
// "efx_event_id1" to "efx_event_id8" (default -1). Returns the class index. Unused: the cfg 0 case (all -1); the one
// caller, LoadTreeClassData, passes each dyno node.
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

// Takes the next tree id, stores t for it in gTreesById and widens the first to last id range of class cls to include
// it. Returns gTreeHandleBase plus the id.
s32 RegisterTreeHit(ValMatrix* t, int cls) {
    TreeClass* c = &gTreeClasses[cls];
    int id = gTreeCount++;
    gTreesById[id] = t;
    if (c->first < 0) {
        c->first = id;
        c->last = id;
    } else {
        c->last = id;
    }
    return gTreeHandleBase + id;
}

// For each tree class: wobble unless no_wobble; with a "drop_model" child, reads drop_hit and count, makes room for
// count drop bodies, copies the class name and places count of the model at y -1000 with the class's config
// (TreeHit's Added collects them into drops by that name).
void InitializeTreeObstacles(void) {
    TreeClass* c;
    int i;
    int n;
    const char* model;
    ValueNode* node;

    for (i = 0; i < gTreeClassCount; i++) {
        c = &gTreeClasses[i];
        c->wobble = !c->cfg->GetBool("no_wobble", 0);
        node = c->cfg->FindChild("drop_model");
        if (node) {
            c->dropHit = node->GetFloat("drop_hit");
            model = node->GetValue("model");
            n = node->GetIntValue("count");
            c->maxDrops = n;
            c->nDrops = 0;
            c->drops = new ("tc_obst") Body*[c->maxDrops];
            memset(c->drops, 0, c->maxDrops * sizeof(Body*));
            const char* name = c->cfg->GetValue("name");
            SafeStrCopy(c->name, name, sizeof(c->name));
            for (int j = 0; j < n; j++) {
                ValMatrix m;
                m.rot.Identity();
                RVec3& pos = m.pos;
                pos.x = 0.0f;
                pos.z = 0.0f;
                pos.y = -1000.0f;
                PlaceObjectWithLift(model, &m, c->cfg);
            }
        }
    }
}

// Stores the time and, for each of the 8 shake slots holding a tree, tilts the tree's matrix (from its saved copy)
// about the world x axis by 10 degrees * sin(9 t), fading to 0 over 2 s from the start; after that ends the shake.
// The tree draw (UpdateAndDrawTrees) calls it each drawn view with the world time, the physics clock, which stops
// while paused; Hit's 8 s rule reads the same stored time.
void UpdateTreeShakeAnimations(f32 time) {
    gTreeShakeTime = time;
    for (int i = 0; i < 8; i++) {
        Shake* s = &gTreeShakes[i];
        if (s->tree) {
            f32 t = gTreeShakeTime - s->start;
            if (t >= -0.01f && t < 2.0f) {
                ValMatrix m = s->mtx;
                RVec3 a;
                f32 w = (f32)sin(9.0f * MaxF(t, 0.0f));
                f32 k = (1.0f - t / 2.0f) * (10.0f * (M_PI / 180.0f) * w);
                ScaleVector(&a, s->axis, k);
                TurnOuter(&m.rot, a);
                *s->tree = m;
            } else {
                EndTreeShake(s);
            }
        }
    }
}

// Sets each car slot's last tree hit time to -1000.0f, ends all 8 shakes, and moves each tree below y -2000.0f up by
// 9000 and turns its shadow on. Called by InitializeTreeHitSystem and ResetRacePhysics; the latter then turns the
// solids back on (EnableTrackCollision).
void ResetTreeHits(void) {
    for (int i = 0; i < kRaceCarSlots; i++) {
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

// Does nothing; called by InitializeTreeHitSystem and by ResetWorldState.
void ResetTreeHitState(void) {}

// Subtracts the first tree event handle to get the tree index used by shake slots and the matrix table.
static inline int ObjId(SurfBody* tree) {
    return tree->GetEventId() - gTreeHandleBase;
}

// sphcoll's felling rule (ResolveShapeContact) calls it. Ends any shake of the tree; unless it is already below -2000,
// posts each of its class's events (physics message 10, an emitter spawn from sh_trkefx.val, Kenya's trkefx.val, 1 m
// above the tree's base, with the car's velocity and ground hint), moves the drawn tree 9000 m down, turns its shadow
// off and disables its trunk solid (SetEnabled 0: collision skips it, though it stays put; its message 12, which shows
// or hides a trackobj StaticOb of that id, finds none).
void DestroyTree(SurfBody* tree, int car) {
    Shake* s = gTreeShakes;
    for (int i = 0; i < 8; i++, s++) {
        int id = ObjId(tree);
        if (s->tree && s->index == id) {
            EndTreeShake(s);
        }
    }
    int id = ObjId(tree);
    if (id >= 0 && id < gTreeCount) {
        TreeClass* c = FindTreeClassById(id);
        ValMatrix** tbl = gTreesById;
        if (tbl[id]->pos.y > -2000.0f) {
            CarBody* r = GetRaceCarRec(car);
            Spawn ev;
            ev.vel = r->vel;
            ev.slot = r->hint[0];
            for (u32 j = 0; j < 8; j++) {
                if (c->events[j] >= 0) {
                    ev.pos = tbl[id]->pos;
                    ev.pos.y += 1.0f;
                    ev.id = c->events[j];
                    AppendPhysEvent(10, &ev, sizeof(ev));
                }
            }
            tbl[id]->pos.y += -9000.0f;
            tree->SetEnabled(0);
            SetTreeShadowOn(tbl[id], 0);
        }
    }
}
