// Rings: the stunt rings that "?" bubbles bring up in an Excite race, and Ring Challenge's (Freestyle in the code,
// ringchal.cpp); Gate Challenge's: zone.cpp. On race load (BetaMaster or RingChalMaster constructor) InitRings reads
// the event's ring file by difficulty (difficulty.val ring_file_key): 0 = ring_file (Excite Race tier Excite, Challenge
// Normal, Versus, Tutorial), 1 = ring_file_m (Super Excite, Super), 2 = ring_file_h (Mirror). Excite tracks: 1-4 sets
// of 5 rings (Tutorial: one set of 3), radius mostly 12 m at difficulty 0, 6 m at 1-2; models stunt_ring_<r>.mod,
// r = 6, 9, 12 only. All sets start off. Excite: when a player truck takes a "?" bubble, a "ring_set" event
// (actseq.cpp) in the action sequence it starts switches on the sets of that name, for the event's length (10-20 s) or,
// with none, until the sequence's other events end. A ring on and not yet passed is hit when a truck's centre is within
// its radius of the ring's centre, marking it passed. Excite tests only player trucks still racing (unfinished, time
// left; never the AI) and feeds the RINGS combo (stunts.cpp): rings under 2 s apart add up, 1-5 = 1-5 stars,
// 5 = SUPER RINGS (Super Rings achievement). Freestyle: its two events set radius_score_mode (freestyle_ring_<r>.mod,
// +1 m hit radius); 18 one-ring sets (6 spots x 3 sizes), one on at a time (first at the start, next after a hit or a
// pass of its plane); a hit scores 5/10/15 stars at 12/9/6 m (ringchal.cpp). Passed is one flag per ring for all trucks
// (Versus: first truck through takes it), cleared only when its set is switched on again or the race (re)starts.
// Fades: 0.25 s; a passed ring draws with mask 4 and goes off 0.5 s later. No effect: CheckOrder and load warnings
// (DebugPrint is empty). Talks to: actseq, betarace, ringchal, stunts (via betarace), difficulty, model, phystask.
#include "game/ring.h"
#include "game/mem.h"
#include "game/physics.h"
#include <string.h>
#include "game/common.h"
#include "game/difficulty.h"
#include "game/res.h"
#include "game/world.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/configroot.h"
#include "game/v2.h"
#include "game/simplearray.h"
#include <revolution/MTX/vec.h>
#include "game/carbody.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include "game/vec3_inl.h"





template <class T>
struct MechaSimpleArray : SimpleArray<T> {
    // Starts the base array with null data and zero capacity and clears the buffer count and pointer.
    MechaSimpleArray(void) : SimpleArray<T>(0, 0) {
        bufCount = 0;
        buf = 0;
    }
    // Releases any array storage still owned at destruction, including the elements in the reserved slots.
    ~MechaSimpleArray(void) { Free(); }
    // Releases the owned array and clears its count, data pointer and
    // capacity before reuse or destruction.
    void Free(void) {
        if (buf) {
            delete[] buf;
            buf = 0;
            bufCount = 0;
            this->data = 0;
            this->count = 0;
            this->cap = 0;
        }
    }
    // The ring loaders discard the old buffer and start with room for n entries.
    void Reserve(int n) {
        Free();
        bufCount = n;
        buf = new ("MechaSimpleArray_tab") T[bufCount];
        this->data = buf;
        this->cap = bufCount;
        this->count = 0;
    }
    s32 pad;       // offset 0xC
    T* buf;        // offset 0x10
    s32 bufCount;  // offset 0x14
};

struct RingType {
    // Marks a new ring type as unloaded so the model search can safely reuse its slot.
    RingType(void) { loaded = 0; }
    // Unloads the ring model if the type still holds it when its array is destroyed.
    ~RingType(void) { Unload(); }
    // Unloads the model and clears loaded only when the ring type is marked as loaded.
    void Unload(void) {
        if (loaded) {
            mrModelUnload(model);
            loaded = 0;
        }
    }
    void Make(int i);
    int Fits(const struct Ring* ring);
    u8 loaded;      // offset 0x0
    // freestyle_ring_<radius>.mod in radius score mode, else stunt_ring_<radius>.mod.
    char name[30];  // offset 0x1
    s32 model;      // offset 0x20
    // Also the number in the model's file name; 1 to 99.
    s32 radius;     // offset 0x24
};

struct Ring {
    // Starts each reserved ring slot invalid until loading finds a frame and a matching radius.
    Ring(void) { valid = 0; }
    // Clears the ring's validity flag on destruction, leaving its shared model to the ring type.
    ~Ring(void) { valid = 0; }
    u8 valid;        // offset 0x0
    // The "ring" node's radius: the pass distance (1 more in radius score mode).
    s32 radius;      // offset 0x4
    RingType* type;  // offset 0x8
    // The "ring" node's "frame64": its position and axes, packed (Freestyle's plane test uses the z axis).
    ValMatrix frame;  // offset 0xC
    void Load(ValueNode* node);
    int FindType(void);
    // Clears passed, sets passTime to -1, activates the ring and sets fadeTime to the current physics time.
    void Start(void) {
        passed = 0;
        passTime = -1.0f;
        active = 1;
        fadeTime = gPhysicsTime;
    }
    // If active, clears active and sets fadeTime to gPhysicsTime.
    void Stop(void) {
        if (active) {
            active = 0;
            fadeTime = gPhysicsTime;
        }
    }
    // Allows a hit while the ring is active and unpassed, excluding passed rings still on screen.
    int Live(void) { return active && !passed; }
    int Check(CarBody* rec);
    // Clears active and passed, sets passTime to -1 and sets fadeTime to -100.
    void Reset(void) {
        active = 0;
        passed = 0;
        passTime = -1.0f;
        fadeTime = -100.0f;
    }
    // On (fading in) or off (fading out): set by Start; cleared by Load, Stop, Reset, or the draw 0.5 s after a pass.
    u8 active;       // offset 0x3C
    // Set by Check on a hit ("passed" = hit; CountRingsPassedByPlayer's "past" is a plane test); one flag for all
    // trucks. Cleared only by Start and Reset (Stop leaves it set).
    u8 passed;       // offset 0x3D
    // gPhysicsTime when passed, -1 before.
    f32 passTime;    // offset 0x40
    // gPhysicsTime when it last appeared or went (-100 at first): it scales and fades over 0.25 s, timed by
    // GetWorldTime (the drawn physics time, up to a tick behind).
    f32 fadeTime;    // offset 0x44
};

struct RingSet {
    // Starts a reserved ring set invalid until the loader accepts a named set.
    RingSet(void) { valid = 0; }
    // Invalidates the set on destruction. Its rings belong to a separate array.
    ~RingSet(void) { valid = 0; }
    void Load(ValueNode* node);
    void Enable(void);
    void Disable(void);
    u8 valid;       // offset 0x0
    // The ring file "ring_set" node's "name", which the set is looked up by (actseq's "ring_set" events give it).
    char name[30];  // offset 0x1
    // The set's rings are gRings[first] to gRings[first + count - 1].
    s32 first;      // offset 0x20
    s32 count;      // offset 0x24
    // Set by Enable; cleared by Disable, Load and ResetRingSystem; never read.
    u8 enabled;     // offset 0x28
};

struct RingMaster {
    static void CheckOrder(RingSet* set);
};

u8 radiusScoreMode;  // radius_score_mode

MechaSimpleArray<RingType> gRingTypes;
MechaSimpleArray<Ring> gRings;
MechaSimpleArray<RingSet> gRingSets;


#include "game/strcopy.h"

// Loads the ring model of radius i (freestyle_ring_i.mod in radius score mode, else stunt_ring_i.mod) when that file
// exists.
inline void RingType::Make(int i) {
    if (radiusScoreMode) {
        SafeSprintf(name, 30, "freestyle_ring_%d.mod", i);
    } else {
        SafeSprintf(name, 30, "stunt_ring_%d.mod", i);
    }
    if (ResourceExists(name)) {
        model = mrModelLoad(name, 0, 0);
        radius = i;
        loaded = 1;
        DebugPrint("RingType: created %d/%s", i, name);
    }
}

// Matches the exact model radius (6, 9 or 12 on disc) before the hit test can add one.
inline int RingType::Fits(const Ring* ring) { return radius == ring->radius; }

// The index of the first ring type that fits the ring, or -1.
inline int Ring::FindType(void) {
    int k;
    for (k = 0; k < gRingTypes.count; k++) {
        if (gRingTypes[k].Fits(this)) {
            return k;
        }
    }
    return -1;
}

// Reads a ring's radius and frame64 from the node and finds its type; a missing value or type is only logged and the
// ring stays invalid. A new ring is not active.
inline void Ring::Load(ValueNode* node) {
    if (node->Has("radius")) {
        if (node->Has("frame64")) {
            int idx;
            radius = node->GetIntValue("radius");
            frame = node->GetMatrix("frame64");
            idx = FindType();
            if (idx >= 0) {
                type = &gRingTypes[idx];
                active = 0;
                fadeTime = -100.0f;
                valid = 1;
            } else {
                DebugPrint("RingInfo: can't find a RingType with radius %d", radius);
            }
        } else {
            DebugPrint("RingInfo: value 'frame64' not in table");
        }
    } else {
        DebugPrint("RingInfo: value 'radius' not in table");
    }
}


// Reads the set's name and its "ring" children, keeping the valid rings (dropping the others) and checking their
// order. The set starts disabled.
inline void RingSet::Load(ValueNode* node) {
    if (node->Has("name")) {
        ValueNode* c;
        int j;
        SafeStrCopy(name, node->GetValue("name"), sizeof(name));
        first = gRings.count;
        count = 0;
        for (j = 0; (c = node->GetChildAt(j)) != 0; j++) {
            if (strcmp(c->GetName(), "ring") == 0) {
                Ring* r = gRings.Add();
                r->valid = 0;
                r->Load(c);
                if (r->valid) {
                    count++;
                } else {
                    gRings.RemoveLast();
                }
            }
        }
        RingMaster::CheckOrder(this);
        enabled = 0;
        valid = 1;
    } else {
        DebugPrint("RingSet: value 'name' not found in table");
    }
}

// No effect (DebugPrint prints nothing): for a set of more than 2 rings, would log "THESE RINGS ARE OUT OF ORDER" when
// a step from one ring to the next points against the step from the first ring to the second.
inline void RingMaster::CheckOrder(RingSet* set) {
    if (set->count > 2) {
        ValVec3 d0;
        int k;
        Ring* a = &gRings.data[set->first];
        Ring* b = &gRings.data[set->first + 1];
        SubtractVec3(&d0, b->frame.pos, a->frame.pos);
        for (k = set->first + 2; k < set->first + set->count; k++) {
            ValVec3 d;
            Ring* p = &gRings.data[k - 1];
            Ring* q = &gRings.data[k];
            SubtractVec3(&d, q->frame.pos, p->frame.pos);
            if (PSVECDotProduct(&d, &d0) < 0.0f) {
                DebugPrint("----------------------------------------------------");
                DebugPrint("rings(%s): THESE RINGS ARE OUT OF ORDER", set->name);
                DebugPrint("----------------------------------------------------");
                break;
            }
        }
    }
}

// Enables the set and starts each of its rings.
inline void RingSet::Enable(void) {
    int k;
    enabled = 1;
    for (k = 0; k < count; k++) {
        gRings[first + k].Start();
    }
}

// Disables the set and stops each of its rings.
inline void RingSet::Disable(void) {
    int k;
    enabled = 0;
    for (k = 0; k < count; k++) {
        gRings[first + k].Stop();
    }
}

// For a live ring: when the car is within the radius (plus 1 in radius score mode), marks the ring passed with the
// physics time and returns 1.
inline int Ring::Check(CarBody* rec) {
    int hit = 0;
    if (Live()) {
        f32 rad = radius;
        if (radiusScoreMode) {
            rad += 1.0f;
        }
        if (PSVECSquareDistance(&rec->mtx.pos, &frame.pos) < rad * rad) {
            passed = 1;
            hit = 1;
            passTime = gPhysicsTime;
        }
    }
    return hit;
}

void InitializeRadiusScoreRings(void);
void LoadRingSetsFromTable(void);
void FreeRingResources(void);
void UnloadRingData(void);

// Initializes radius scoring and ring types, then loads ring sets if the event names a table that opens.
void InitRings(void) {
    InitializeRadiusScoreRings();
    LoadRingSetsFromTable();
}

// At each race (re)start (BetaMaster::Reset, RingChalMaster::Reset): clears every set's enabled flag and resets every
// ring, so it is off at once (no fade-out) and not passed.
void ResetRingSystem(void) {
    int i;
    for (i = 0; i < gRingSets.count; i++) {
        gRingSets[i].enabled = 0;
    }
    for (i = 0; i < gRings.count; i++) {
        gRings[i].Reset();
    }
}

// Enables each set of that name; returns whether there was one. Callers: actseq RingMaster_ASE::Activate and
// Freestyle's Arena::ActivateRingSet.
int ActivateRingSetByName(const char* name) {
    int found = 0;
    int i;
    for (i = 0; i < gRingSets.count; i++) {
        if (strcasecmp(gRingSets[i].name, name) == 0) {
            RingSet* set = &gRingSets[i];
            set->Enable();
            found = 1;
        }
    }
    return found;
}

// Disables each set of that name. Callers: actseq RingMaster_ASE (a timed set's end, Stop, Rearm) and Freestyle's
// Arena::Deactivate.
void FindAndDisableRingSet(const char* name) {
    int i;
    for (i = 0; i < gRingSets.count; i++) {
        if (strcasecmp(gRingSets[i].name, name) == 0) {
            RingSet* set = &gRingSets[i];
            set->Disable();
        }
    }
}

// The number of new hits (Ring::Check: rings on and not yet passed, each then marked passed) by the truck of car index
// player now; 0 without a car. Callers: BetaMaster::Update (player trucks only) and Freestyle's Arena::Step.
int CountPlayerRingEffects(int player) {
    CarBody* rec = GetRaceCarRec(player);
    if (rec) {
        int n = 0;
        int i;
        for (i = 0; i < gRings.count; i++) {
            if (gRings.At(i)->Check(rec)) {
                n++;
            }
        }
        return n;
    }
    return 0;
}

// Draws the set's rings, last first, fading each in or out over 0.25 s by scaling its model and its alpha
// (SetDrawAlpha): a passed ring is drawn with mask 4, others with mask 2, and a ring that is drawn (alpha above 0.01)
// and was passed goes inactive 0.5 s after it was passed.
static inline void UpdateRings(int set) {
    Ring* r;
    f32 now;
    RingSet* s = &gRingSets[set];
    int k = s->count;
    while (k-- > 0) {
        r = &gRings[s->first + k];
        if (r->valid) {
            now = GetWorldTime();
            f32 a = LerpRange(0.0f, 0.25f, 0.0f, 1.0f, now - r->fadeTime);
            a = r->active ? a : 1.0f - a;
            if (a > 0.01f) {
                ValMatrix m;
                SetDrawAlpha(a);
                m = r->frame;
                ScaleVector(&m.rot.x, m.rot.x, a);
                ScaleVector(&m.rot.y, m.rot.y, a);
                ScaleVector(&m.rot.z, m.rot.z, a);
                if (r->passed) {
                    DrawModelMasked(r->type->model, &m, -1, 4);
                    if (now - r->passTime > 0.5f && r->active) {
                        r->active = 0;
                        r->fadeTime = gPhysicsTime;
                    }
                } else {
                    DrawModelMasked(r->type->model, &m, -1, 2);
                }
                ResetTevAlpha();
            }
        }
    }
}

// Draws all the ring sets.
void UpdateRingSet(void) {
    int i;
    for (i = 0; i < gRingSets.count; i++) {
        UpdateRings(i);
    }
}

// Frees ring sets and rings first, then unloads each ring type and frees the type array.
void ShutdownRings(void) {
    FreeRingResources();
    UnloadRingData();
}

// Freestyle's map marker (ShowSetGems): for a set of that name whose ring of the same index (gRings[i]: the set's own
// ring only because every Freestyle set has one) has that radius, that ring's x and z; (0, 0) when none. ShowSetGems
// passes the radius of the size in the set's name (12/9/6 for _5/_10/_15), so the radius test always holds.
V2 FindRingPosition(const char* name, int radius) {
    int i;
    for (i = 0; i < gRingSets.count; i++) {
        if (strcasecmp(gRingSets[i].name, name) == 0 && radius == gRings[i].radius) {
            return V2C(gRings[i].frame.pos.x, gRings[i].frame.pos.z);
        }
    }
    return V2C(0.0f, 0.0f);
}

// Freestyle's past-the-plane test (Arena::Step: a miss, and when to switch on the next set): for each set of that
// name counts the ring with the same index as the set (gRings[i]: the set's own ring only because every Freestyle set
// has one) when the player's car is past it: the car-to-ring vector dotted with the ring's own z axis is negative.
int CountRingsPassedByPlayer(const char* name, int player) {
    int n = 0;
    CarBody* rec = GetRaceCarRec(player);
    if (rec) {
        int i;
        for (i = 0; i < gRingSets.count; i++) {
            if (strcasecmp(gRingSets[i].name, name) == 0) {
                Ring* r = &gRings[i];
                ValVec3 d;
                SubtractVec3(&d, r->frame.pos, rec->mtx.pos);
                if (PSVECDotProduct(&d, &r->frame.rot.z) < 0.0f) {
                    n++;
                }
            }
        }
    }
    return n;
}

// The number of ring sets of that name (Freestyle's Arena::Step: 1, the past-the-plane count that closes a set).
int CountRingsNamed(const char* name) {
    int n = 0;
    int i;
    for (i = 0; i < gRingSets.count; i++) {
        if (strcasecmp(gRingSets[i].name, name) == 0) {
            n++;
        }
    }
    return n;
}

// Reads radius_score_mode and loads ring types for the radii 1 to 99 whose model file exists, keeping the first 5
// found (the list has room for 5).
void InitializeRadiusScoreRings(void) {
    int i;
    radiusScoreMode = GetRaceEventInfo()->node->GetBool("radius_score_mode", 0);
    gRingTypes.Reserve(5);
    for (i = 1; gRingTypes.HasRoom() && i < 100; i++) {
        RingType* t = gRingTypes.Add();
        t->Unload();
        t->Make(i);
        if (!t->loaded) {
            gRingTypes.RemoveLast();
        }
    }
}

// Reserves 180 rings and 36 ring sets, then loads the table the event names under the key from the "ring_file_key"
// difficulty tuning string and keeps each "ring_set" node that loads as valid. InitRings calls it.
void LoadRingSetsFromTable(void) {
    ValueNode* vals;
    const char* key;
    gRings.Reserve(180);
    gRingSets.Reserve(36);
    vals = GetRaceEventInfo()->node;
    key = GetDifficultyTuningString("ring_file_key");
    if (vals->Has(key)) {
        ValueTable* table = TryLoadValueTable(vals->GetValue(key));
        if (table) {
            ValueNode* node;
            int i;
            for (i = 0; (node = table->GetChild(i)) != 0; i++) {
                if (strcmp(node->GetName(), "ring_set") == 0) {
                    RingSet* s = gRingSets.Add();
                    s->valid = 0;
                    s->Load(node);
                    if (!s->valid) {
                        gRingSets.RemoveLast();
                    }
                }
            }
            FreeValueTable(table);
        } else {
            DebugPrint("RingMaster: can't load ring_file '%s'", vals->GetValue("ring_file"));
        }
    } else {
        DebugPrint("RingMaster: contest table has no 'ring_file' entry");
    }
}

// Frees the ring set array and then the ring array, leaving the ring types for UnloadRingData.
void FreeRingResources(void) {
    gRingSets.Free();
    gRings.Free();
}

// Unloads each ring type in order before freeing the ring type array.
void UnloadRingData(void) {
    int i;
    for (i = 0; i < gRingTypes.count; i++) {
        gRingTypes[i].Unload();
    }
    gRingTypes.Free();
}
