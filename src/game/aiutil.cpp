// Ground markings and tree shadows use these helpers to set directions and distances in the horizontal plane.
// A tree shadow follows the light direction across the ground. The tree's scale affects both width and length.
// If the ground height halfway along the shadow is nonzero, the slope there can shorten the shadow.
// In Ring Challenge the game takes a marking's forward and sideways directions from the placed object.
// The game uses the second of the two sizes in the marking description for both its width and length,
// then turns the marking a quarter turn.
// Unused: no event enables the boost areas that would use the same math. A separate list with room for
// 20 entries also goes unused. Each event type replaces the defaults for the finish, intro length and effects.
// Talks to: xlobj, boostman, amaster.
#include "game/common.h"
#include "game/mem.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/gamemode.h"
#include "game/v2.h"
#include "game/simplearray.h"
#include "game/mathutil.h"
#include <math.h>
#include "game/aiutil.h"


FixedSimpleArray<void*, 20> lbl_8042FD84;  // never used

// Unused: after reading a boost area, this would free the temporary boundary.
void FreeArenaBound(void* p) { MemFreeType1(p); }

// Normalizes a two-component vector in place, assuming nonzero length.
void NormalizeVector(V2* v) {
    f32 inv = 1.0f / (f32)sqrt(Len2(v->x, v->y));
    v->x *= inv;
    v->y *= inv;
}

// Unused: to find a direction across a triangular boost area, the game would subtract the midpoint
// of one edge from a corner. It would work out both coordinate differences before storing either one.
void CalculateVectorDifference(V2* r, const V2* a, const V2* b) {
    f32 x = a->x - b->x;
    f32 y = a->y - b->y;
    r->x = x;
    r->y = y;
}

// Multiplies both components by s before storing either, so the input can be scaled in place.
void ScaleVector2f(V2* r, const V2* a, f32 s) {
    f32 x = a->x * s;
    f32 y = a->y * s;
    r->x = x;
    r->y = y;
}

// Unused: would add two horizontal positions or add a sideways shift to a point on a boost area.
// The game would work out both sums before storing either one.
void AddVector2D(V2* r, const V2* a, const V2* b) {
    f32 x = a->x + b->x;
    f32 y = a->y + b->y;
    r->x = x;
    r->y = y;
}

// Unused: would add the squared differences in the two horizontal coordinates. For a triangular
// boost area, the game would compare each corner with itself, giving zero every time.
f32 CalculateDistanceSquared(const V2* a, const V2* b) {
    V2C d(a->x - b->x, a->y - b->y);
    return Len2(d.x, d.y);
}

// Unused: this default would keep the event open. Each of the four event types decides when to finish.
int GameMode::IsDone(void) const { return 0; }

// Unused: this default would give the intro five seconds. The tutorial or the event sets the actual duration.
f32 GameMode::GetIntroTime(void) { return 5.0f; }

// Unused: this default would draw nothing. Each event type supplies its own effects pass.
void GameMode::DrawEffects(void) {}
