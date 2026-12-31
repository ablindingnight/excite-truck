// Small 2D vector helpers and stubs, next to a 20-entry pointer list that nothing
// here uses any more.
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

// Unused because no event enables the boost manager. Would free the temporary boundary after parsing a boost area.
void FreeArenaBound(void* p) { MemFreeType1(p); }

// Normalizes a two-component vector in place, assuming nonzero length.
void NormalizeVector(V2* v) {
    f32 inv = 1.0f / (f32)sqrt(Len2(v->x, v->y));
    v->x *= inv;
    v->y *= inv;
}

// Computes both components of a minus b before storing either one.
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

// Computes both components of a plus b before storing either one.
void AddVector2D(V2* r, const V2* a, const V2* b) {
    f32 x = a->x + b->x;
    f32 y = a->y + b->y;
    r->x = x;
    r->y = y;
}

// Returns the squared distance between two 2D points by summing the squared x and y differences.
f32 CalculateDistanceSquared(const V2* a, const V2* b) {
    V2C d(a->x - b->x, a->y - b->y);
    return Len2(d.x, d.y);
}

// All four event masters decide completion themselves. This unused default would keep the event open.
int GameMode::IsDone(void) const { return 0; }

// Unused five-second default. A tutorial or the event master supplies the actual intro time.
f32 GameMode::GetIntroTime(void) { return 5.0f; }

// All event masters replace this empty effects pass.
void GameMode::DrawEffects(void) {}
