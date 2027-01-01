// Unused: this would put spinning coins and stars on the course. It needs a "coin_file"
// setting, which no shipped event has. The pickups that change the terrain and give
// invincibility are handled separately in betarace.
// 1. Read each group from the event's coin file. Place rows across a path, fill a
//    four-sided area with a grid, put a coin or star at each marked point or scatter
//    coins at listed positions and heights. Each rainbow row repeats the same colours.
// 2. Set the models on the terrain with any extra height added. Draw untaken items
//    in enabled groups, skipping distant rows and grids. Reset puts collected items back.
// 3. Reaching S grade while racing within the time limit would turn on collection
//    for that player. Finishing would turn it off. Only collect if the previous
//    physics step recorded the truck's position. With a collision shape, cover both positions
//    with a rectangle aligned with the truck and enlarged for its size. Otherwise test just its
//    centre. Allow for item size, ignore local height and take at most one item per enabled group.
// 4. Return counts by kind. Only yellow coins would add to the score, at the event's
//    value per coin or three points each if no value was given.
// Talks to: betarace, arenabnd, ground, model and mrender.
#include "game/ptrint.h"
#include "game/pickup.h"
#include "game/arenabnd.h"
#include "game/phystask.h"
#include "game/physics.h"
#include <stdio.h>
#include <string.h>
#include "game/rmtx.h"
#include "game/lerpv2.h"
#include "game/common.h"
#include "game/mem.h"
#include "game/ground.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/sqrtf.h"
#include "game/shapes.h"
#include "game/v2.h"
#include "game/simplearray.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/carbody.h"
#include "game/mathutil.h"
#include <math.h>
#include "game/v2ops.h"





#include "game/bound.h"
#include "game/vec3_inl.h"




struct PickupType {
    // A kCoinArea* type; kCoinAreaTypeEnd ends gPickupTypes.
    s32 type;           // offset 0x0
    const char* model;  // offset 0x4
    // ARGB: the light colour the model is drawn with; the top byte is the draw alpha.
    u32 color;          // offset 0x8
    // 0x5FFFFFFF in every entry, never read.
    u32 color2;         // offset 0xC
    // The loaded model, -1 if it failed to load.
    s32 handle;         // offset 0x10
    // Half the longest side of the model's box, the reach used when collecting.
    f32 radius;         // offset 0x14
    // Lifts the model so the bottom of its box sits on the ground.
    f32 yoff;           // offset 0x18
    // Pickups of this type added; never read.
    s32 count;          // offset 0x1C
};

PickupType gPickupTypes[] = {
    {0, "growcoin.mod", 0xFFFFFF00, 0x5FFFFFFF},
    {kCoinAreaCoin, "growcoin.mod", 0xFFFFFF00, 0x5FFFFFFF},
    {kCoinAreaRedCoin, "growcoin.mod", 0xFFFF0000, 0x5FFFFFFF},
    {kCoinAreaBlueCoin, "growcoin.mod", 0xFF0000FF, 0x5FFFFFFF},
    {kCoinAreaStar, "growstar.mod", 0xFFFFFF00, 0x5FFFFFFF},
    {kCoinAreaTypeEnd},
};

struct Pickup {
    // Would clear the type pointer in each coin pickup slot. Shipped events leave this manager unbuilt.
    Pickup(void) { type = 0; }
    // Would clear one slot's type pointer when the unused coin manager's pickup array is destroyed.
    ~Pickup(void) { type = 0; }
    // The unused coin system would count a pickup as live if it has a type and has not been taken.
    int Live(void) { return type && !taken; }
    void Draw(void);
    PickupType* type;  // offset 0x0
    ValVec3 pos;        // offset 0x4
    // Extra height above the ground, added after yoff.
    f32 hover;         // offset 0x10
    u8 taken;          // offset 0x14
};

struct PickupGroup {
    // EnableGroups and DisableGroups pick groups by it.
    s32 id;       // offset 0x0
    u8 enabled;   // offset 0x4
    // The group's bounding circle on the ground, 1.1 times the bound's farthest point; only if hasBound.
    V2 center;    // offset 0x8
    f32 radius;   // offset 0x10
    // The group is objs[first] to objs[first + count - 1].
    s32 first;    // offset 0x14
    s32 count;    // offset 0x18
    u8 hasBound;  // offset 0x1C
    // No pickup in the group is live.
    u8 done;      // offset 0x1D
};

// Car footprint test history: the position the car had last frame.
struct PickupTrack {
    // Leaves each global tracking slot at its zero-initialized values. The unused coin reset would set the frame to -1.
    PickupTrack(void) {}
    // gPhysicsFrame when pos was stored; -1 for none.
    s32 frame;   // offset 0x0
    ValVec3 pos;  // offset 0x4
};


PickupType* get_pickup_type_info(int type);

struct PickupObjMan {
    PickupObjMan(void);
    void Reset(void);
    ~PickupObjMan(void);
    void BeginGroup(Bound* bound, int id);
    // EnablePickupGroups turns on all groups with this ID in one pass.
    void EnableGroups(int id) {
        int i;
        for (i = 0; i < groups.count; i++) {
            if (groups[i].id == id) {
                groups[i].enabled = 1;
            }
        }
    }
    // DisablePickupGroups turns off all groups with this ID in one pass.
    void DisableGroups(int id) {
        int i;
        for (i = 0; i < groups.count; i++) {
            if (groups[i].id == id) {
                groups[i].enabled = 0;
            }
        }
    }
    // The unused coin draw loop would visit this many slots in the group, including pickups already taken.
    int GroupSize(int i) const { return groups.data[i].count; }
    // The unused coin draw and collection loops would index the pickup array relative to the group's first slot.
    Pickup* GroupPickup(int i, int j) { return &objs[groups[i].first + j]; }
    void UpdateGroups(void);
    void Add(int type, const V2& pos, f32 hover);
    FixedSimpleArray<Pickup, 5000> objs;       // offset 0x0
    FixedSimpleArray<PickupGroup, 100> groups;  // offset 0x1D4CC
    // Add puts pickups in the last group; BeginGroup sets it, the makers clear it.
    u8 grouping;                        // offset 0x1E158
};

// Starts a new pickup group at the next object, with the given id: with a bound its center and a radius (1.1 times
// the farthest point's distance), without one none. Pickups added from now on belong to it, until grouping is
// switched off.
inline void PickupObjMan::BeginGroup(Bound* bound, int id) {
    PickupGroup* g = groups.Add();
    if (bound) {
        int i;
        g->hasBound = 1;
        g->center = CalculateBoundCenter(bound);
        g->radius = 0.0f;
        for (i = 0; i < bound->n; i++) {
            f32 dd = DistanceSquared2D(g->center, bound->pts[i]);
            g->radius = MaxF(g->radius, dd);
        }
        g->radius = 1.1f * (f32)sqrt(g->radius);
    } else {
        g->hasBound = 0;
        g->center.x = 0.0f;
        g->center.y = 0.0f;
        g->radius = 0.0f;
    }
    g->first = objs.count;
    g->count = 0;
    g->done = 0;
    g->id = id;
    g->enabled = 1;
    grouping = 1;
}

// Adds a pickup of the type on the ground at the position, raised by the type's yoff plus the hover, not taken, and
// counted in its type, and has the ground's height deforms move pos.y as the ground morphs (AddGroundHeightDeform). It
// joins the current group. The branch for no open group never runs: every maker calls BeginGroup before its first Add.
inline void PickupObjMan::Add(int type, const V2& pos, f32 hover) {
    Pickup* pickup = &objs.data[objs.count++];
    pickup->type = 0;
    pickup->type = get_pickup_type_info(type);
    FromGround(&pickup->pos, &pos);
    pickup->hover = hover;
    SnapToGroundWithHint(0, &pickup->pos);
    pickup->pos.y += pickup->type->yoff;
    pickup->pos.y += pickup->hover;
    pickup->taken = 0;
    AddGroundHeightDeform(pickup->pos.x, pickup->pos.z, &pickup->pos.y, 1);
    get_pickup_type_info(type)->count++;
    if (grouping) {
        groups.Back().count++;
    } else {
        if (groups.count == 0 || groups.Back().hasBound) {
            PickupGroup* g = &groups.data[groups.count++];
            g->hasBound = 0;
            g->first = objs.count - 1;
            g->count = 0;
            g->done = 0;
        }
        groups.Back().count++;
    }
}

namespace {

class PickupMaker {
public:
    // Provides empty base cleanup for the four local makers in the unused coin loader.
    virtual ~PickupMaker(void) {}
    virtual int Match(const char* name) = 0;
    virtual int Make(ValueNode* n, PickupObjMan* m, const f32* params) = 0;
};

class CoinStripPickupMaker : public PickupMaker {
public:
    // The unused coin loader's local strip maker has no resources of its own to release.
    virtual ~CoinStripPickupMaker(void) {}
    virtual int Match(const char* name);
    virtual int Make(ValueNode* node, PickupObjMan* manager, const f32* params);
};

class CoinBoxPickupMaker : public PickupMaker {
public:
    // The unused coin loader's local box maker needs no special cleanup on return.
    virtual ~CoinBoxPickupMaker(void) {}
    virtual int Match(const char* name);
    virtual int Make(ValueNode* node, PickupObjMan* manager, const f32* params);
};

class SinglesPickupMaker : public PickupMaker {
public:
    // The unused coin loader needs no cleanup for the local maker of individual stars and coins.
    virtual ~SinglesPickupMaker(void) {}
    virtual int Match(const char* name);
    virtual int Make(ValueNode* node, PickupObjMan* manager, const f32* params);
};

class PoopPickupMaker : public PickupMaker {
public:
    // The unused coin loader checks the poop prefix first. Its local maker needs no special cleanup.
    virtual ~PoopPickupMaker(void) {}
    virtual int Match(const char* name);
    virtual int Make(ValueNode* node, PickupObjMan* manager, const f32* params);
};

}  // namespace

PickupObjMan* gPickupObjManager;

ValMatrix gPickupSpinFrames[16];
PickupTrack gPickupTracks[kRaceCarSlots];



// Loads the model of each of the 5 pickup types and clears its count, then takes the radius (half the largest box
// side) and yoff (minus the box's lowest y); mrModelLoad never returns -1, so the test always passes. Is not grouping.
inline PickupObjMan::PickupObjMan(void) {
    PickupType* t = gPickupTypes;
    int i;
    for (i = 0; i < 5; i++) {
        t->handle = mrModelLoad(t->model, 0, 0);
        t->count = 0;
        if (t->handle != -1) {
            f32 box[6];
            f32 m;
            f32 w;
            GetModelBox(t->handle, box);
            m = box[5] - box[4];
            w = box[3] - box[2];
            m = MaxF(w, m);
            w = box[1] - box[0];
            m = MaxF(w, m);
            t->radius = 0.5f * m;
            t->yoff = -box[2];
        }
        t++;
    }
    grouping = 0;
}

// The table entry for the pickup type; an unknown type is fatal.
PickupType* get_pickup_type_info(int type) {
    PickupType* t;
    for (t = gPickupTypes; t->type != kCoinAreaTypeEnd; t++) {
        if (t->type == type) {
            return t;
        }
    }
    GamePanic("get_pickup_type_info: invalid type %d passed!", type);
    return gPickupTypes;
}

struct StripName {
    // prefix picks the row by node name, fmt reads the count and group id from it.
    const char* prefix;  // offset 0x0
    const char* fmt;     // offset 0x4
    // A kCoinArea* type; kCoinAreaTypeEnd ends the table.
    s32 type;            // offset 0x8
};

struct StripTable {
    StripName e[6];
};

const StripTable gCoinStripNames = {{
    {"coin_strip_blue", "coin_strip_blue_%d_%d", kCoinAreaBlueCoin},
    {"coin_strip_red", "coin_strip_red_%d_%d", kCoinAreaRedCoin},
    {"coin_strip_yellow", "coin_strip_yellow_%d_%d", kCoinAreaCoin},
    {"coin_strip_star", "coin_strip_star_%d_%d", kCoinAreaStar},
    {"coin_strip", "coin_strip_%d_%d", kCoinAreaCoin},
    {0, 0, kCoinAreaTypeEnd},
}};


// Unused because no US event sets coin_file. Would calculate the distance between two boundary points in XY.
static inline f32 Dist(const BoundPt* a, const BoundPt* b) {
    V2C d(b->x - a->x, b->y - a->y);
    return sqrt(Len2(d.x, d.y));
}

// Unused because no US event sets coin_file. Would test for the coin_strip prefix, ignoring case.
inline int CoinStripPickupMaker::Match(const char* name) {
    const char* p = "coin_strip";
    return strncasecmp(name, p, strlen(p)) == 0;
}

// Unused: a coin_strip with at least two points would form one group. Divide the path
// length by the requested row spacing and round down to at least one interval. Space rows
// evenly including both ends. Centre each row across the path. The strip_wid_step_size
// setting gives the distance between neighbouring items in a row (default 10 units).
// coin_strip_rainbow repeats yellow, red, blue, red, yellow across each row. Otherwise the
// prefix chooses the item and the numbers give the row width in items and the group ID
// (defaults one item and ID -1). Return one for a group made and zero for a rejected strip.
inline int CoinStripPickupMaker::Make(ValueNode* node, PickupObjMan* manager, const f32* params) {
    const char* pre;
    StripName* s;
    BoundPt* seg;
    int ty;
    s32* rt;
    Bound* b;
    bool rainbow;
    int count;
    int id;
    f32 len;
    int steps;
    f32 spacing;
    int limit;
    int k;
    int type;
    if (!Match(node->GetName())) {
        DebugPrint("CoinStripPickupMaker: table name \"%s\" is not a match", node->GetName());
        return 0;
    }
    b = ParseBoundPoints(node);
    if (b->n < 2) {
        DebugPrint("CoinStripPickupMaker: bound for table \"%s\" has less than two points", node->GetName());
        MemFreeType1(b);
        return 0;
    }
    rainbow = strcasecmp(node->GetName(), "coin_strip_rainbow") == 0;
    count = 1;
    id = -1;
    type = kCoinAreaTypeEnd;
    if (rainbow) {
        count = 5;
    } else {
        StripTable names = gCoinStripNames;
        for (s = names.e; s->type != kCoinAreaTypeEnd; s++) {
            pre = s->prefix;
            if (strncasecmp(node->GetName(), pre, strlen(pre)) == 0) {
                break;
            }
        }
        // Never true: s points into names.e, and the "coin_strip" entry matches every name Match lets in.
        if (!s) {
            DebugPrint("CoinStrip: table name \"%s\" doesn't make much sense to me!", node->GetName());
            type = kCoinAreaCoin;
        } else {
            sscanf(node->GetName(), s->fmt, &count, &id);
            type = s->type;
        }
    }
    len = 0.0f;
    limit = b->n;
    for (k = 1; k < limit; k++) {
        len += Dist(&b->pts[k - 1], &b->pts[k]);
    }
    steps = MaxI((int)(len / params[1]), 1);
    spacing = len / (f32)steps;
    manager->BeginGroup(b, id);
    s32 rainbowTypes[5] = {kCoinAreaCoin, kCoinAreaRedCoin, kCoinAreaBlueCoin, kCoinAreaRedCoin, kCoinAreaCoin};
    f32 along = 0.0f;
    int last;
    seg = b->pts;
    int si = 1;
    int i;
    int c;
    for (i = 0; i <= steps; i++) {
        last = b->n - 1;
        f32 t;
        V2 dir;
        f32 inv;
        f32 d;
        while (si < last && (d = Dist(&seg[0], &seg[1])) < along) {
            along -= d;
            seg++;
            si++;
        }
        t = along / Dist(&seg[0], &seg[1]);
        if (1.0f < t) {
            t = 1.0f;
        }
        CalculateVectorDifference(&dir, &seg[1], &seg[0]);
        // Rotates a copy of dir to (dir.y, -dir.x) and normalizes it without checking for zero length. The
        // original dir places the base point.
        V2 perp = dir;
        V2 base;
        Perpendicular(&perp);
        inv = 1.0f / (f32)sqrt(Len2(perp.x, perp.y));
        ScaleVector2f(&perp, &perp, inv);
        base.x = seg[0].x + dir.x * t;
        base.y = seg[0].y + dir.y * t;
        rt = rainbowTypes;
        for (c = 0; c < count; c++) {
            f32 off = params[2] * (0.5f + ((f32)c - 0.5f * (f32)count));
            V2 p;
            p.x = base.x + perp.x * off;
            p.y = base.y + perp.y * off;
            if (rainbow) {
                ty = *rt;
            } else {
                ty = type;
            }
            manager->Add(ty, p, 0.0f);
            rt++;
        }
        along += spacing;
    }
    manager->grouping = 0;
    MemFreeType1(b);
    return 1;
}

// Sets the 16 pickup spin frames to rotations about Y that turn once a second (from the physics frame plus the tick
// alpha), each offset by 1/16 of a turn. Pickup::Draw picks one frame per type, so only four are drawn.
void UpdatePickupSpinFrames(void) {
    ValMatrix* m = gPickupSpinFrames;
    int i;
    f32 sub = gPhysicsTickAlpha;
    f32 t = kFrameTime * ((f32)gPhysicsFrame + sub);
    for (i = 0; i < 16; i++) {
        m->rot.SetRotY(2.0f * M_PI * (t + (f32)i / 16.0f));
        m++;
    }
}


// Makes the pickup manager and, when the event has a "coin_file", reads that table: "coin_params" may override the
// box, strip and strip width step sizes (4, 30, 10), and each node goes to the first maker whose name matches (poop,
// coin_strip, coin_box, then star/coin singles). Ends by resetting the pickups.
void InitPickups(void) {
    ValueNode* vals = GetEvent(GetPhysicsRaceOpts()->event)->node;
    CoinStripPickupMaker strip;
    CoinBoxPickupMaker box;
    SinglesPickupMaker singles;
    PoopPickupMaker poop;
    PickupMaker* makers[] = {&poop, &strip, &box, &singles, 0};
    gPickupObjManager = new ("PickupObjMan") PickupObjMan;
    if (vals->Has("coin_file")) {
        f32 params[3] = {4.0f, 30.0f, 10.0f};
        ValueNode* node;
        ValueTable* table;
        bool has = vals->FindChild("coin_params") != 0;
        if (has) {
            ValueNode* p = vals->FindChild("coin_params");
            params[0] = p->GetFloat("box_step_size", params[0]);
            params[1] = p->GetFloat("strip_step_size", params[1]);
            params[2] = p->GetFloat("strip_wid_step_size", params[2]);
        }
        table = TryLoadValueTable(vals->GetValue("coin_file"));
        if (table) {
            int i;
            for (i = 0; (node = table->GetChild(i)) != 0; i++) {
                PickupMaker** m;
                for (m = makers; *m; m++) {
                    if ((*m)->Match(node->GetName())) {
                        (*m)->Make(node, gPickupObjManager, params);
                        break;
                    }
                }
            }
            FreeValueTable(table);
        }
    }
    ResetPickups();
}

// Clears the pickup types' counts, the objects' types and the groups, and unloads each type's model.
inline PickupObjMan::~PickupObjMan(void) {
    int i;
    for (i = 0; i < 5; i++) {
        gPickupTypes[i].count = 0;
    }
    int n = objs.count;
    while (n-- > 0) {
        objs[n].type = 0;
    }
    objs.count = 0;
    groups.count = 0;
    grouping = 0;
    for (i = 0; i < 5; i++) {
        if (gPickupTypes[i].handle != -1) {
            mrModelUnload(gPickupTypes[i].handle);
            gPickupTypes[i].handle = -1;
        }
    }
}

// Unused coin cleanup would delete the manager and unload models with handles other than -1. The pointer stays set.
void FreePickupObjMan(void) { delete gPickupObjManager; }

// For each pickup, snaps its position to the ground, raises it by its type's yoff and its hover and clears taken; then
// clears done on every group.
inline void PickupObjMan::Reset(void) {
    int groupIndex;
    Pickup* pickup;
    int i;
    for (i = 0; i < objs.count; i++) {
        pickup = &objs[i];
        SnapToGroundWithHint(0, &pickup->pos);
        pickup->pos.y += pickup->type->yoff;
        pickup->pos.y += pickup->hover;
        pickup->taken = 0;
    }
    for (groupIndex = 0; groupIndex < groups.count; groupIndex++) {
        groups[groupIndex].done = 0;
    }
}

// Resets the pickup object manager, then sets the pickup track frame to -1 for every car slot.
void ResetPickups(void) {
    gPickupObjManager->Reset();
    PickupTrack* e = gPickupTracks;
    for (int i = 0; i < kRaceCarSlots; i++) {
        (e++)->frame = -1;
    }
}

// Draws an untaken pickup whose type has a nonzero model handle: lights it with the type's colour (ambient at half),
// sets the alpha from the colour's top byte, and draws the model at pos in the spin frame picked from its type's
// address, so all pickups of one type turn together.
inline void Pickup::Draw(void) {
    if (type && type->handle && !taken) {
        u32 col = type ? type->color : 0xFFFFFFFF;
        int o1 = SetRenderLightColor(col);
        u32 o2 = SetRenderAmbientColor(((col >> 24) >> 1) << 24 | (((col >> 16) & 0xFF) >> 1) << 16 |
                             (((col >> 8) & 0xFF) >> 1) << 8 | ((col & 0xFF) >> 1));
        ValMatrix* x;
        SetDrawAlpha((f32)(col >> 24) / 255.0f);
        x = &gPickupSpinFrames[((PtrInt)type / 12) & 15];
        x->pos.x = pos.x;
        x->pos.y = pos.y;
        x->pos.z = pos.z;
        DrawWholeModel(type->handle, x);
        SetRenderLightColor(o1);
        SetRenderAmbientColor(o2);
        ResetTevAlpha();
    }
}

// Draws the pickups of each enabled group, skipping a group with a bound when the camera (in x and z) is 600 or more
// outside its circle; each untaken one is drawn on a spin frame in its type's colour.
void DrawPickups(void) {
    ValMatrix* cam = GetCameraMatrix();
    V2C c;
    PickupGroup* g;
    int i;
    int j;
    c.SetXZ(cam->pos);
    for (i = 0; i < gPickupObjManager->groups.count; i++) {
        g = &gPickupObjManager->groups[i];
        if (g->enabled) {
            if (g->hasBound) {
                f32 len = (f32)sqrt(DistanceSquared2D(c, g->center));
                f32 r = g->radius;
                if (!(len - r < 600.0f)) {
                    continue;
                }
            }
            for (j = 0; j < gPickupObjManager->GroupSize(i); j++) {
                gPickupObjManager->GroupPickup(i, j)->Draw();
            }
        }
    }
}

// Turns the 16 spin frames, then marks the groups whose pickups are all gone.
inline void PickupObjMan::UpdateGroups(void) {
    UpdatePickupSpinFrames();
    for (int i = 0; i < groups.count; i++) {
        PickupGroup* group = &groups[i];
        if (!group->done) {
            group->done = 1;
            for (int j = 0; j < group->count; j++) {
                if (objs[group->first + j].Live()) {
                    group->done = 0;
                    break;
                }
            }
        }
    }
}

// Unused in shipped events. Would update coin spin and mark groups complete when no live pickups remain.
void UpdatePickups(void) { gPickupObjManager->UpdateGroups(); }


// Takes the pickups the player's car swept through since the last physics frame (only when it was tracked then): at
// most one per enabled, unfinished group, counted by type, with n[5] the number of finished groups. Saves the car's
// position and frame on every call.
PickupCounts CollectPickups(int player) {
    PickupCounts res;
    CarBody* rec;
    memset(&res, 0, sizeof(res));
    rec = GetRaceCarRec(player);
    if (gPhysicsFrame - 1 == gPickupTracks[player].frame) {
        int done = 0;
        f32 r = 0.0f;
        V2C pos;
        V2 lo;
        V2 hi;
        SphereGroup* car;
        int i;
        pos.SetXZ(rec->mtx.pos);
        lo.x = 0.0f;
        lo.y = 0.0f;
        hi.x = 0.0f;
        hi.y = 0.0f;
        // With a collision group, expand the sweep in the current car frame by 1.1 times the box half sizes in X and Z.
        car = rec->nAdded > 0 ? (SphereGroup*)rec->sub[0] : 0;
        if (car) {
            ValVec3 l;
            BoxShape* dims;
            InverseTransformPoint(&l, gPickupTracks[player].pos, &rec->mtx);
            dims = car->child;
            lo.x = MinF(l.x, 0.0f) - 1.1f * dims->HalfX();
            lo.y = MinF(l.z, 0.0f) - 1.1f * dims->HalfZ();
            hi.x = MaxF(l.x, 0.0f) + 1.1f * dims->HalfX();
            hi.y = MaxF(l.z, 0.0f) + 1.1f * dims->HalfZ();
            r = SqrtF(Sq(dims->HalfX()) + Sq(dims->HalfZ()));
        }
        // Test any group bound at the current position, then check live pickups against the sweep.
        for (i = 0; i < gPickupObjManager->groups.count; i++) {
            PickupGroup* g = &gPickupObjManager->groups[i];
            if (g->done) {
                done++;
            } else if (g->enabled) {
                if (g->hasBound) {
                    V2C d(pos.x - g->center.x, pos.y - g->center.y);
                    if (!((f32)sqrt(Len2(d.x, d.y)) < r + g->radius)) {
                        continue;
                    }
                }
                for (int j = 0; j < g->count; j++) {
                    if (gPickupObjManager->GroupPickup(i, j)->Live()) {
                        Pickup* pickup = gPickupObjManager->GroupPickup(i, j);
                        ValVec3 l;
                        f32 rad;
                        InverseTransformPoint(&l, pickup->pos, &rec->mtx);
                        rad = pickup->type ? pickup->type->radius : 0.0f;
                        if (l.x + rad > lo.x && l.x - rad < hi.x && l.z + rad > lo.y && l.z - rad < hi.y) {
                            pickup->taken = 1;
                            res.n[pickup->type ? pickup->type->type : kCoinAreaTypeEnd]++;
                            break;
                        }
                    }
                }
            }
        }
        res.n[5] = done;
    }
    gPickupTracks[player].pos.x = rec->mtx.pos.x;
    gPickupTracks[player].pos.y = rec->mtx.pos.y;
    gPickupTracks[player].pos.z = rec->mtx.pos.z;
    gPickupTracks[player].frame = gPhysicsFrame;
    return res;
}

// Shipped events lack coin_file. An unfinished player at grade zero would otherwise enable all groups with ID 1.
void EnablePickupGroups(int id) { gPickupObjManager->EnableGroups(id); }

// Disables all pickup groups with the supplied id.
void DisablePickupGroups(int id) {
    gPickupObjManager->DisableGroups(id);
}

// Unused because no US event sets coin_file. Would test for the coin_box prefix, ignoring case.
inline int CoinBoxPickupMaker::Match(const char* name) {
    const char* p = "coin_box";
    return strncasecmp(name, p, strlen(p)) == 0;
}

// The pickup type for cell (j, i) of a "coin_box_2" grid of ny by nx steps: with j and i folded to their distance from
// the nearer edge, 3 when the larger plus half the smaller (rounded down) is under 3, 2 when under 5, else 1.
static inline int PickCoinRingRound(int j, int i, int ny, int nx) {
    int lo;
    int hi;
    int v;
    if (j > ny - j) {
        j = ny - j;
    }
    if (i > nx - i) {
        i = nx - i;
    }
    lo = MinI(i, j);
    hi = MaxI(i, j);
    v = hi + lo / 2;
    if (v < 3) {
        return 3;
    }
    int r = 1;
    if (v < 5) {
        r = 2;
    }
    return r;
}

// The pickup type for cell (j, i) of a "coin_box" grid of ny by nx steps: the smaller of j and i, each folded to its
// distance from the nearer edge, gives type 1 at 0 or 1, 2 at 2 and 3 from 3 on.
static inline int PickCoinRingSquare(int j, int i, int ny, int nx) {
    if (i > nx - i) {
        i = nx - i;
    }
    if (j > ny - j) {
        j = ny - j;
    }
    if (i < j) {
        j = i;
    }
    int r;
    if (j > 2) {
        return 3;
    }
    r = 1;
    if (j > 1) {
        r = 2;
    }
    return r;
}

// For a "coin_box" node with a 4-point bound, lays one group of pickups in a grid box_step_size apart: a column per
// step along the longer pair of sides, running across between them; each pickup's type comes from its distance to
// the edges, or for "coin_box_2" to the nearest corner. Returns 0 for another name or a bad bound.
inline int CoinBoxPickupMaker::Make(ValueNode* node, PickupObjMan* manager, const f32* params) {
    f32 off;
    Bound* b;
    int np;
    f32 e[4];
    int a;
    int i0;
    int i2;
    f32 w;
    int nx;
    f32 rest;
    int (*pick)(int, int, int, int);
    int i;
    if (!Match(node->GetName())) {
        DebugPrint("CoinBoxPickupMaker: table name \"%s\" is not a match", node->GetName());
        return 0;
    }
    b = ParseBoundPoints(node);
    np = b->n;
    if (np < 4 || np > 4) {
        DebugPrint("CoinBoxPickupMaker: bound %s has %d points, should have 4", node->GetName(), np);
        MemFreeType1(b);
        return 0;
    }
    // Use the longer pair's mean length to choose the column gap count. Edges 1 and 3 win a tie.
    e[0] = Dist(&b->pts[1], &b->pts[0]);
    e[1] = Dist(&b->pts[1], &b->pts[2]);
    e[2] = Dist(&b->pts[3], &b->pts[2]);
    e[3] = Dist(&b->pts[3], &b->pts[0]);
    a = !(e[0] + e[2] > e[1] + e[3]);
    i2 = (a + 2) % 4;
    i0 = a % 4;
    w = 0.5f * (e[i0] + e[i2]);
    nx = 1;
    int s = (int)(w / params[0]);
    if (s > 1) {
        nx = s;
    }
    rest = w - (f32)nx * params[0];
    pick = PickCoinRingSquare;
    if (strcasecmp(node->GetName(), "coin_box_2") == 0) {
        pick = PickCoinRingRound;
    }
    // Center the columns, then center each column's pickups using the distance left over on that span.
    manager->BeginGroup(b, -1);
    for (i = 0; i <= nx; i++) {
        f32 t = (0.5f * rest + (f32)i * params[0]) / w;
        int ny;
        int j;
        const V2C pa = LerpV2(b->pts[i0], b->pts[(a + 1) % 4], t);
        const V2C pb = LerpV2(b->pts[(a + 3) % 4], b->pts[i2], t);
        f32 l = Dist(&pb, &pa);
        ny = 1;
        int s = (int)(l / params[0]);
        if (s > 1) {
            ny = s;
        }
        off = l - (f32)ny * params[0];
        for (j = 0; j <= ny; j++) {
            f32 s = (0.5f * off + (f32)j * params[0]) / l;
            V2 pt = LerpV2(pa, pb, s);
            manager->Add(pick(j, i, ny, nx), pt, 0.0f);
        }
    }
    manager->grouping = 0;
    MemFreeType1(b);
    return 1;
}

// Accepts names beginning with star or coin, ignoring case.
inline int SinglesPickupMaker::Match(const char* name) {
    return strncasecmp(name, "star", 4) == 0 || strncasecmp(name, "coin", 4) == 0;
}

// For a node named "star..." or "coin...": starts a group without a bound (id from "star%d" or "coin%d", else -1) and
// adds a star (type 4) or coin (type 1) at each of its bound points. Returns 1, or 0 for another name.
inline int SinglesPickupMaker::Make(ValueNode* node, PickupObjMan* manager, const f32* params) {
    int type;
    int id;
    Bound* b;
    int i;
    if (!Match(node->GetName())) {
        DebugPrint("SinglesPickupMaker: table name \"%s\" is not a match!", node->GetName());
        return 0;
    }
    if (strncasecmp("star", node->GetName(), 4) == 0) {
        type = kCoinAreaStar;
    } else if (strncasecmp("coin", node->GetName(), 4) == 0) {
        type = kCoinAreaCoin;
    } else {
        // Never reached: Match lets in only names that start with "star" or "coin".
        DebugPrint("SinglesPickupMaker: can't find CoinAreaPickupType for table %s", node->GetName());
        return 0;
    }
    id = -1;
    if (type == kCoinAreaCoin) {
        sscanf(node->GetName(), "coin%d", &id);
    } else if (type == kCoinAreaStar) {
        sscanf(node->GetName(), "star%d", &id);
    }
    b = ParseBoundPoints(node);
    manager->BeginGroup(0, id);
    for (i = 0; i < b->n; i++) {
        manager->Add(type, b->pts[i], 0.0f);
    }
    manager->grouping = 0;
    MemFreeType1(b);
    return 1;
}

// Unused because no US event sets coin_file. Would test for the poop prefix, ignoring case.
inline int PoopPickupMaker::Match(const char* name) {
    const char* p = "poop";
    return strncasecmp(name, p, strlen(p)) == 0;
}

// Reads the group id from a "poop_%d" table name (-1 when absent), starts a group with no bound and adds a type 1
// pickup at each child's "loc" with its "hit" as the hover; returns 1.
inline int PoopPickupMaker::Make(ValueNode* node, PickupObjMan* manager, const f32* params) {
    int id = -1;
    int i;
    ValueNode* c;
    sscanf(node->GetName(), "poop_%d", &id);
    manager->BeginGroup(0, id);
    for (i = 0; (c = node->GetChildAt(i)) != 0; i++) {
        manager->Add(kCoinAreaCoin, c->GetPoint("loc"), c->GetFloat("hit"));
    }
    manager->grouping = 0;
    return 1;
}
