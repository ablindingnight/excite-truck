// Unused: marked landing areas would let a truck earn a special jump award. No US event enables them.
// All four recognised event types leave the areas off. The game does not recognise the extra
// turbo strip race definitions. No markings appear in races or replays.
// The usual landing boost is separate and does not need an area.
// Race setup skips the areas. On landing, the game skips checking wheel positions against them.
// Runs but does nothing: the game still tries to draw the markings and update their colours,
// but there are no areas to update.
// The only US area file is boosters_opt1.val. No event names it and the default name is boosters.val.
// Three points would define a rectangle of lines and arrows on the ground.
// The landing zone would extend one metre past each side and two metres past each end of the markings.
// The truck would have to land away from water after more than 0.35 seconds in the air and
// exceed the minimum jump time. Any wheel inside the extended zone as seen from above would count,
// even if a different wheel touched down.
// Each view would colour the arrows for the truck it follows. Restart would clear those colours
// and the truck assignments. Leaving the race would release the areas and textures.
// Talks to: phystask, arenabnd, ground, carbody, betarace, stunts, efxman, mrender, texture.
#include "game/arenabnd.h"
#include "game/race.h"
#include "game/common.h"
#include "game/vecmul.h"
#include "game/mem.h"
#include "game/ground.h"
#include "game/world.h"
#include "game/mrender.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/spot.h"
#include "game/v2.h"
#include "game/v2ops.h"
#include "game/lerpv2.h"
#include "game/simplearray.h"
#include "game/raceopts.h"
#include "game/gamedb.h"
#include "game/math_types.h"
#include "game/carbody.h"
#include "game/plainvec.h"
#include "game/mathutil.h"
#include <math.h>
#include "game/boostman.h"
#include "game/aiutil.h"



#include "game/bound.h"
#include "game/physics.h"
#include "game/heightfld.h"
#include "game/vec3_inl.h"

// One grid vertex of a boost area. Not a TVtx: its position is a Spot, which is set from a ground point.
struct BoostVtx {
    void Emit(u32 draw_color, int idx);
    // No US event enables BoostMan. Grid position uses undeformed ground height plus terrain deformation.
    Spot pos;   // offset 0x0
    // No US event enables BoostMan. Vertex colour starts at -1 and is replaced for each draw pass.
    u32 color;  // offset 0xC
    // No US event enables BoostMan. Texture u runs from 0 to 1 across the grid width.
    f32 u;      // offset 0x10
    // No US event enables BoostMan. Texture v falls from 1 to 0 along the grid length.
    f32 v;      // offset 0x14
};

struct BoostArea {
    // Starts with null bound and vertex pointers. No event type enables the boost manager that owns these areas.
    BoostArea(void) {
        bound = 0;
        verts = 0;
    }
    // Unused boost areas. A null bound keeps destruction from freeing the bound and vertex storage twice.
    ~BoostArea(void) { Free(); }
    // Unused boost grid. Each X position would occupy a run of ny vertices with Y varying fastest.
    int Index(int x, int y) const { return x * ny + y; }  // Grid index shared by construction and rendering.
    // Returns a pointer to the boost area vertex at index x times ny plus y.
    BoostVtx* Vtx(int x, int y) {
        return &verts[Index(x, y)];
    }
    // The area destructor and BoostMan::Clear release the bound and vertices
    // together when the bound is present.
    void Free(void) {
        if (bound) {
            MemFreeType1(bound);
            bound = 0;
            delete[] verts;
            verts = 0;
        }
    }
    // No US event enables BoostMan. Three points define a trigger rectangle extended beyond the grid on all four sides.
    Bound* bound;     // offset 0x0
    // No US event enables BoostMan. The nx by ny vertex array is freed with the trigger bound.
    BoostVtx* verts;  // offset 0x4
    // No US event enables BoostMan. Column count along the length, rounded from length / 5 with a minimum of two.
    s32 nx;           // offset 0x8
    // No US event enables BoostMan. Vertices across each column, rounded from width / 5 with a minimum of two.
    s32 ny;           // offset 0xC
    // No US event enables BoostMan. The expanded bound centre gets undeformed ground height and is never read.
    Spot center;      // offset 0x10
};

// Fixed-capacity array of active boost areas (Count() and At() are defined below near RenderBoostArea).
struct BoostAreaArray : SimpleArray<BoostArea> {
    // Unused boost manager storage. The area list would draw from 100 embedded slots and drop rejected entries.
    BoostAreaArray(void) : SimpleArray<BoostArea>(storage, 100) {}
    int Count(void) const;
    BoostArea* At(int i);
    BoostArea storage[100];  // offset 0xC
};

struct PlayerBoost {
    // Sets car and last to -1 and clears the flag, colors and timer. No event type enables this boost manager.
    void Reset(void) {
        car = -1;
        Clear();
    }
    // PlayerBoost::Reset clears the flag, both colours and the timer here and sets last to -1.
    void Clear(void) {
        flag = 0;
        color0 = 0;
        color1 = 0;
        last = -1.0f;
        timer = 0.0f;
    }
    // No US event enables BoostMan. Step resets this view on a car change. -1 means no car.
    s32 car;     // offset 0x0
    // No US event enables BoostMan. AirRanked would select red arrows only while the yellow timer is nonpositive.
    u8 flag;     // offset 0x4
    // No US event enables BoostMan. Previous boostTime for a valid car, initially -1.
    f32 last;    // offset 0x8
    // No US event enables BoostMan. Rising boostTime during drive boost sets 1. The arrow timer can decay below zero.
    f32 timer;   // offset 0xC
    u32 color0;  // offset 0x10: arrows
    u32 color1;  // offset 0x14: lines
};

#include "game/physlistener.h"

namespace {
class BoostMan;
}

void RenderBoostArea(BoostArea* area, u32 color);


// Stores color and passes a vertex with idx as the triangle flag. No event type enables this boost manager.
inline void BoostVtx::Emit(u32 draw_color, int idx) {
    color = draw_color;
    AddStripDrawVertex(pos, u, v, color, idx);
}

// Unused boost grid. Keeping at least two samples per axis would leave both interpolation divisors positive.
inline int Max(int a, int b) { return b > a ? b : a; }

// Unused boost grid. Two adjacent edges supply lengths for rounding the sample counts in five-unit steps.
inline f32 Dist(const V2* a, const V2* b) { return Distance2D(a, b); }



namespace {
class BoostMan : public IRaceListener {
public:
    // Loads the booster textures and areas, then clears all four car
    // assignments and resets the players before listening to physics.
    BoostMan(void) {
        int i;
        lines = LoadTextureByName("bstrlines.tex", 0);
        arrows = LoadTextureByName("bstrarrows.tex", 0);
        LoadAreas();
        for (i = 0; i < 4; i++) {
            cars[i] = -1;
            players[i].Reset();
        }
        AddPhysicsListener(this);
    }
    void LoadAreas(void);
    int AddArea(ValueNode* node);
    // Clears the slot's car index to -1 and resets its player boost state. No event type enables this manager.
    void Init(int i) {
        cars[i] = -1;
        players[i].Reset();
    }
    virtual void Init(void);
    virtual void Start(void);
    virtual void Restart(void);
    virtual void Step(void);
    virtual void End(void);
    virtual ~BoostMan(void);
    // Calls Free on each boost area in areas and resets areas.count to zero.
    void Clear(void) {
        for (int i = 0; i < areas.count; i++) {
            areas[i].Free();
        }
        areas.count = 0;
    }

    s32 lines;                          // offset 0x4: texture
    s32 arrows;                         // offset 0x8: texture
    // No US event enables BoostMan. Four view slots track car changes and the two drawing colours.
    PlayerBoost players[4];             // offset 0xC
    // No US event enables BoostMan. DrawView records the car for Step. Each view starts at -1.
    s32 cars[4];                        // offset 0x6C
    // Unused. No US event type sets 0x200000 to load areas from booster_file or its default boosters.val.
    BoostAreaArray areas;  // offset 0x7C
};
// Unused: would build a rectangular grid on the ground from the midpoint of the first two points
// to the third. The wheel test would reach one metre beyond each side and two metres beyond each end.
// Exactly three points would count as success. The game would discard areas with any other point count.
inline int BoostMan::AddArea(ValueNode* node) {
    BoostArea* area;
    Bound* b;
    int ok;
    area = &areas.data[areas.count++];
    b = ParseBoundPoints(node);
    ok = 0;
    // Build a 4-corner oriented rectangle from the 3-point bound and sample its heightfield vertex grid.
    if (b->n == 3) {
        int best = -1;
        int k;
        for (k = 0; k < b->n; k++) {
            if (best < 0 || CalculateDistanceSquared(&b->pts[best], &b->pts[best % b->n]) >
                                CalculateDistanceSquared(&b->pts[k], &b->pts[k % b->n])) {
                best = k;
            }
        }
        V2C tip(b->pts[(best + 2) % b->n]);
        V2C mid;
        AddVector2D(&mid, &b->pts[best], &b->pts[(best + 1) % b->n]);
        ScaleVector2f(&mid, &mid, 0.5f);
        V2C dir;
        CalculateVectorDifference(&dir, &tip, &mid);
        NormalizeVector(&dir);
        V2C side;
        CalculateVectorDifference(&side, &b->pts[best], &mid);
        AddScaled(&side, &side, -Dot(&dir, &side), &dir);
        area->bound = NewBound(4);
        AddVector2D(&area->bound->pts[0], &mid, &side);
        AddScaled(&area->bound->pts[1], &mid, -1.0f, &side);
        AddScaled(&area->bound->pts[2], &tip, -1.0f, &side);
        AddVector2D(&area->bound->pts[3], &tip, &side);
        area->bound->n = 4;
        area->ny = Max(2, (int)((2.5f + Dist(&area->bound->pts[0], &area->bound->pts[1])) / 5.0f));
        area->nx = Max(2, (int)((2.5f + Dist(&area->bound->pts[1], &area->bound->pts[2])) / 5.0f));
        area->verts = new ("BoostArea_v") BoostVtx[area->ny * area->nx];
        int x;
        for (x = 0; x < area->nx; x++) {
            f32 s = (f32)x / (f32)(area->nx - 1);
            f32 t;
            V2C l(LerpV2(area->bound->pts[1], area->bound->pts[2], s));
            V2C r(LerpV2(area->bound->pts[0], area->bound->pts[3], s));
            int y;
            for (y = 0; y < area->ny; y++) {
                t = (f32)y / (f32)(area->ny - 1);
                V2C p(LerpV2(l, r, t));
                BoostVtx* vertex = &area->verts[x * area->ny + y];
                vertex->pos.From(p);
                vertex->pos.y = GetUndeformedGroundHeight(vertex->pos.x, vertex->pos.z);
                AddGroundHeightDeform(vertex->pos.x, vertex->pos.z, &vertex->pos.y, 0);
                vertex->color = -1;
                vertex->u = t;
                vertex->v = 1.0f - s;
            }
        }
        // Expand the 2D trigger polygon outward for detection and cache its world-space center.
        NormalizeVector(&side);
        AddScaled(&area->bound->pts[0], &area->bound->pts[0], 1.0f, &side);
        AddScaled(&area->bound->pts[0], &area->bound->pts[0], -2.0f, &dir);
        AddScaled(&area->bound->pts[1], &area->bound->pts[1], -1.0f, &side);
        AddScaled(&area->bound->pts[1], &area->bound->pts[1], -2.0f, &dir);
        AddScaled(&area->bound->pts[2], &area->bound->pts[2], -1.0f, &side);
        AddScaled(&area->bound->pts[2], &area->bound->pts[2], 2.0f, &dir);
        AddScaled(&area->bound->pts[3], &area->bound->pts[3], 1.0f, &side);
        AddScaled(&area->bound->pts[3], &area->bound->pts[3], 2.0f, &dir);
        V2C c(CalculateBoundCenter(area->bound));
        area->center.From(c);
        area->center.y = GetUndeformedGroundHeight(area->center.x, area->center.z);
        ok = 1;
    } else {
        DebugPrint("BoostArea: table %s is not an ArenaBound with three points!", node->GetName());
    }
    FreeArenaBound(b);
    return ok;
}

// Adds an area for each entry of the event's booster_file (boosters.val when not set), dropping the ones AddArea
// rejects; nothing when the file does not load. BoostMan's constructor calls it.
inline void BoostMan::LoadAreas(void) {
    ValueTable* table;
    int i;
    ValueNode* node;
    const char* name = GetEvent(GetPhysicsRaceOpts()->event)->node->GetString("booster_file", "boosters.val");
    table = TryLoadValueTable(name);
    if (table) {
        for (i = 0; (node = table->GetChild(i)) != 0; i++) {
            if (!AddArea(node)) {
                areas.RemoveLast();
            }
        }
        FreeValueTable(table);
    }
}
}  // namespace

BoostMan* gBoostManager;

// Creates a boost manager only for race type bit 0x200000. No shipped event type sets it.
void CreateBoostManager(void) {
    if (GetPhysicsRaceOpts()->type & 0x200000) {
        gBoostManager = new ("BoostMan") BoostMan();
    }
}

// Returns 1 when one of rec's four wheels (wheels[j].local placed by rec->mtx) is inside the x-z bound of any of
// m's areas, else 0. (IsCarInBoostArea calls it.)
static inline int InArea(BoostMan* m, CarBody* rec) {
    int hit;
    CbWheel* ws;
    int i;
    int j;
    ws = rec->wheels;
    for (i = 0; i < m->areas.count; i++) {
        for (j = 0; j < 4; j++) {
            ValVec3 p = ws[j].local;
            MulVecM(&p, &p, &rec->mtx.rot);
            AddVec3(&p, p, rec->mtx.pos);
            BoostArea* area = &m->areas[i];
            hit = area->bound && IsPointInBound(area->bound, p.x, p.z);
            if (hit) {
                return 1;
            }
        }
    }
    return 0;
}

// 1 when one of car's wheels is over a boost area (InArea), 0 when none is or there is no boost manager; carbody's
// landing code checks it for the boost-area jump award.
int IsCarInBoostArea(int car) {
    BoostMan* m;
    int r;
    m = gBoostManager;
    r = m != 0;
    if (r) {
        r = InArea(m, GetRaceCarRec(car));
    }
    return r;
}

// Stores on as the flag of each view slot following car, which BoostMan::Step uses for that slot's area colours once
// its boost timer runs out; nothing without a boost manager. BetaCar::Update passes its meter's AirRanked().
void SetPlayerBoostFlag(int car, int on) {
    BoostMan* m = gBoostManager;
    if (m) {
        int i;
        for (i = 0; i < 4; i++) {
            if (car == m->players[i].car) {
                m->players[i].flag = on;
            }
        }
    }
}

// Draws every boost area for the current view, with bstrlines.tex in its color1 then bstrarrows.tex in its color0,
// and notes the view's car in cars for Step (DrawBoostAreas calls it).
static inline void DrawView(BoostMan* m) {
    int view = GetCurrentViewIndex();
    m->cars[view] = GetViewCar(view);
    BeginTexturedDrawWorld(m->lines);
    for (int i = 0; i < m->areas.Count(); i++) {
        RenderBoostArea(m->areas.At(i), m->players[view].color1);
    }
    EndTexturedDraw();
    BeginTexturedDrawWorld(m->arrows);
    for (int i = 0; i < m->areas.Count(); i++) {
        RenderBoostArea(m->areas.At(i), m->players[view].color0);
    }
    EndTexturedDraw();
}

// Calls DrawView on gBoostManager when it is non-null.
void DrawBoostAreas(void) {
    BoostMan* m = gBoostManager;
    if (m) {
        DrawView(m);
    }
}

// Returns the stored number of boost areas.
inline int BoostAreaArray::Count(void) const {
    return this->count;
}

// Draws area's ground grid in color (stored into each vertex) as nx - 1 strips of 2 * ny vertices, one per pair of
// neighbouring columns; nothing without a bound. (DrawView calls it for the lines and the arrows textures.)
void RenderBoostArea(BoostArea* area, u32 color) {
    if (area->bound) {
        int x;
        int i;
        BeginStripDraw(area->ny * ((area->nx - 1) * 2));
        for (i = 1; i < area->nx; i++) {
            int j;
            area->Vtx(i - 1, 0)->Emit(color, 0);
            area->Vtx(i, 0)->Emit(color, 0);
            x = i - 1;
            for (j = 1; j < area->ny; j++) {
                BoostVtx* vertices = area->verts;
                BoostVtx* vertex = &vertices[x * area->ny + j];
                int k = area->Index(x, j);
                vertex->color = color;
                vertex = &vertices[k];
                AddStripDrawVertex(vertex->pos, vertex->u, vertex->v, vertex->color, 1);
                area->Vtx(i, j)->Emit(color, 1);
            }
        }
        EndStripDraw();
    }
}

// Unused: no event loads a marked landing area. The game would look up each area by number to draw
// its lines and arrows. The drawing loops would stay within the list, but this lookup would return
// the area's memory address without checking the number itself.
inline BoostArea* BoostAreaArray::At(int i) {
    return &this->data[i];
}

// Deletes gBoostManager and clears the pointer to zero when non-null.
void ClearBoostManager(void) {
    if (gBoostManager) {
        delete gBoostManager;
        gBoostManager = 0;
    }
}

// Unused: would stop listening for physics updates, free the landing areas and release any line and arrow
// textures loaded for them. No US event enables these areas, so there is no manager to delete at race end.
BoostMan::~BoostMan(void) {
    RemovePhysicsListener(this);
    Clear();
    if (lines != -2) {
        gxForgetTexture(lines);
        lines = -2;
    }
    if (arrows != -2) {
        gxForgetTexture(arrows);
        arrows = -2;
    }
}

// Unused physics hook. The boost manager would load its areas before registering as a listener.
void BoostMan::Init(void) {}

// Unused race start hook. Construction and restart would reset the four player slots separately.
void BoostMan::Start(void) {}

// Calls Init(i) for player indices 0 through 3.
void BoostMan::Restart(void) {
    int i;
    for (i = 0; i < 4; i++) {
        Init(i);
    }
}

// Requires boostTime above 0.001 and driveBoostActive. Step separately tests for an increase in boost time.
static inline int Boosting(const CarBody* rec) {
    return rec->IsBoosting() && rec->driveBoostActive;
}

// Unused: switching trucks would clear that view's colours and timer. A driving boost with more
// than one millisecond left would turn the arrows yellow and the lines white for 1.5 seconds.
// That interval would start on the first update with such a boost after switching to the truck,
// or when the remaining boost time increases. Otherwise the timer would count down.
// With no time left, a jump with a positive stunt rank would give red arrows and white lines.
// With neither time nor rank, the lines would be grey and the arrows invisible.
void BoostMan::Step(void) {
    int i;
    for (i = 0; i < GetViewCount(); i++) {
        int car = cars[i];
        if (car != players[i].car) {
            players[i].Reset();
            players[i].car = car;
        }
        if (players[i].car != -1) {
            CarBody* rec = GetRaceCarRec(players[i].car);
            int boosting = Boosting(rec);
            f32 speed = rec->boostTime;
            if (boosting && speed > players[i].last) {
                players[i].timer = 1.0f;
            } else {
                players[i].timer -= kFrameTime / 1.5f;
            }
            players[i].last = speed;
            if (players[i].timer > 0.0f) {
                players[i].color1 = -1;
                players[i].color0 = 0xFFFFFF00;
            } else if (players[i].flag) {
                players[i].color1 = -1;
                players[i].color0 = 0xFFFF0000;
            } else {
                players[i].color1 = 0xFF7F7F7F;
                players[i].color0 = 0;
            }
        }
    }
}

// Unused physics end hook. The destructor would unregister the manager and free its areas and textures.
void BoostMan::End(void) {}
