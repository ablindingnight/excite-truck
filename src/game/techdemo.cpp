// Tech demo trigger master: the event's "actzone" entries are bounds that, once a car
// on at least the given lap drives into them, fire their "act_seq" sequence at the midpoint of the bound's
// longest edge. Registered as a race listener.
// Main type: TriggerMaster. Talks to: actseq, arenabnd, ground, phystask, eve.
#include "game/actseq.h"
#include "game/arenabnd.h"
#include <string.h>
#include "game/common.h"
#include "game/mathutil.h"
#include "game/carbody.h"
#include "game/mem.h"
#include "game/ground.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/glow.h"
#include "game/v2.h"
#include "game/simplearray.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/deity.h"
#include "game/physics.h"
#include "game/vec3_inl.h"



#include "game/bound.h"



#include "game/physlistener.h"
#include "game/techdemo.h"


struct ActZone {
    void Load(ValueNode* node);
    void Check(int car);
    // Frees the activity zone's bound with MemFreeType1 and clears its pointer.
    void Free(void) {
        MemFreeType1(bound);
        bound = 0;
    }
    // Unused: no shipped event has an "actzone". Ends of the longest edge of the bound's first 3 points, on the ground.
    ZoneVec3 pt[2];    // offset 0x0
    // Unused: the "bound" child's points; a car inside it on lap or later fires seq.
    Bound* bound;  // offset 0x18
    // Unused: the "act_seq" sequence, started with rumble at the midpoint of pt.
    ActionSequence* seq;       // offset 0x1C
    // Unused: "lap" (default 0): the car's lap must be at least this.
    s32 lap;       // offset 0x20
    // Unused: set once seq has started; Start and Restart clear it.
    u8 done;       // offset 0x24
    // Unused: "should_draw" (default 1): a green glow marks pt until done.
    u8 draw;       // offset 0x25
};

class TechDemoMaster : public TriggerMaster, public IRaceListener {
public:
    TechDemoMaster(void);
    virtual ~TechDemoMaster(void);
    virtual void Draw(void);
    // Unused initialization hook. Physics sends Init before the Zone race creates this listener.
    virtual void Init(void) {}
    virtual void End(void);
    virtual void Start(void);
    virtual void Restart(void);
    virtual void Step(void);
    // Always empty: no shipped event has an "actzone" entry. Start fills it without checking the cap of 64.
    FixedSimpleArray<ActZone, 64> zones;  // offset 0x8
    // Draws nothing: zones is always empty.
    Glow glow;                    // offset 0xA14
};


// Registers the new Zone trigger manager for physics callbacks.
inline TechDemoMaster::TechDemoMaster(void) { AddPhysicsListener(this); }

// Creates the Zone race's trigger listener. Shipped events give it no actzone entries to process.
TriggerMaster* CreateTriggerMaster(void) { return new ("TriggerMaster") TechDemoMaster; }

// Removes the physics listener, then frees and clears each zone's bound.
inline TechDemoMaster::~TechDemoMaster(void) {
    int i;
    RemovePhysicsListener(this);
    for (i = 0; i < zones.count; i++) {
        zones[i].Free();
    }
}

// For each untriggered zone with draw set and at least two bound
// points, Glow draws a green strip at each endpoint within range.
inline void TechDemoMaster::Draw(void) {
    int i;
    for (i = 0; i < zones.count; i++) {
        ActZone* z = &zones[i];
        if (z->draw && !z->done && z->bound->n > 1) {
            glow.Draw(z->pt, 2, 0x8000FF00);
        }
    }
}

// Unused end hook. Zone cleanup removes this listener before physics sends End.
inline void TechDemoMaster::End(void) {}

// Starts the sequence if a car is inside on or after the required
// lap. The midpoint sets the rumble position. The done flag stops repeats.
inline void ActZone::Check(int car) {
    if (!done && (int)GetDeityCarLap(car) >= lap && IsCarInBound(GetRaceCarRec(car), bound)) {
        ValVec3 m;
        AddVec3(&m, pt[0], pt[1]);
        ScaleVector(&m, m, 0.5f);
        StartActionSequenceWithRumble(seq, 1, 1, &m);
        done = 1;
    }
}

// For each racer, checks every zone in zones against that car (ActZone::Check).
inline void TechDemoMaster::Step(void) {
    int n = GetRacerCount();
    int c;
    for (c = 0; c < n; c++) {
        int i;
        for (i = 0; i < zones.count; i++) {
            zones[i].Check(c);
        }
    }
}

// Clears done on the first zones.count action zones so they can trigger again.
inline void TechDemoMaster::Restart(void) {
    int i;
    for (i = 0; i < zones.count; i++) {
        zones[i].done = 0;
    }
}

static char ActZoneTag[] = "actzone";
static char SequenceKey[] = "act_seq";
static char LapKey[] = "lap";
static char BoundsTag[] = "bound";

// At race start (IRaceListener::Start) adds a zone for each "actzone" child of the race event's node (act_seq,
// should_draw, lap and bound), not yet done; its two points are the longest edge among the bound's first three
// points, snapped to the ground. Prints how many loaded.
inline void TechDemoMaster::Start(void) {
    f32 best;
    int k;
    int start;
    ActZone* zone;
    ValVec3* p;
    ValueNode* vals = GetEvent(GetPhysicsRaceOpts()->event)->node;
    int i;
    ValueNode* node;
    // Load every "actzone" child from the event node and find the longest side of its bound's first 3 points.
    for (i = 0; (node = vals->GetChildAt(i)) != 0; i++) {
        if (strcmp(node->GetName(), ActZoneTag) == 0) {
            zone = &zones.data[zones.count++];
            Bound* b;
            zone->Load(node);
            b = zone->bound;
            start = 2;
            zone->done = 0;
            V2C e(b->pts[0].x - b->pts[2].x, b->pts[0].y - b->pts[2].y);
            best = Len2(e.x, e.y);
            V2C d;
            s16 h[4];
            for (int edge = 0; edge < 2; edge++) {
                d.Set(b->pts[edge].x - b->pts[edge + 1].x, b->pts[edge].y - b->pts[edge + 1].y);
                f32 len = Len2(d.x, d.y);
                if (len > best) {
                    best = len;
                    start = edge;
                }
            }
            // Project the two endpoints of that longest edge onto the ground and store them on the zone.
            ResetGroundHint(h);
            p = &zone->pt[0];
            for (k = 0; k < 2; k++) {
                BoundPt* q = &zone->bound->pts[(start + k) % 3];
                FromGround(p, q);
                SnapToGroundWithHint(h, p);
                p++;
            }
        }
    }
    DebugPrint("TechDemoMaster: Loaded %d actzones", zones.count);
}

// Looks up the action sequence, reads should_draw and lap with defaults 1 and 0, and parses the zone bounds.
inline void ActZone::Load(ValueNode* node) {
    seq = LoadActionSequence(node->GetValue(SequenceKey));
    draw = node->GetBool("should_draw", 1);
    lap = node->GetInt(LapKey, 0);
    bound = ParseBoundPoints(node->FindChild(BoundsTag));
}
