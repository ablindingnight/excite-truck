// Runs but does nothing: loading either Gate challenge starts a search for extra areas that could trigger actions.
// Neither event defines any, so each unpaused tick has nothing to check here. Scoring gates work separately.
// Unused: the first truck found inside an area on or after the required lap would request the action.
// A race reset would let that area trigger again. The midpoint between its two markers would locate the
// optional rumbling sound. The game never asks to draw these markers.
// Talks to: zone, physics, phystask, deity, arenabnd, actseq, ground.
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
    // Unused: the "bound" points would define the area checked for a truck on or after the required lap.
    Bound* bound;  // offset 0x18
    // Unused: the "act_seq" action. Its optional rumbling sound would come from midway between the markers.
    ActionSequence* seq;       // offset 0x1C
    // Unused: "lap" (default 0): the car's lap must be at least this.
    s32 lap;       // offset 0x20
    // Unused: the first request would prevent another until the next reset, even if the action failed to start.
    u8 done;       // offset 0x24
    // Unused: "should_draw" defaults to on, but the game never asks to draw these green markers.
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

// Unused: Gate never asks to draw these areas. With markers enabled and at least two boundary points,
// each endpoint less than 225 metres from the camera would get a green strip. The first action request
// for that area would hide both strips until the next reset.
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

// Unused: a truck inside the area on or after the required lap would request the action and any rumbling sound.
// The sound would come from midway between the markers. Even an unsuccessful request would stop repeats until reset.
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

// At race start, look for "actzone" entries in the event. Neither Gate challenge has any. The game keeps
// the count but never prints it. Each area would start ready to trigger, with an action, a choice of whether
// to draw markers, a minimum lap and a boundary. Of the first three boundary points, the game would try
// to place the two farthest apart on the ground.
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
