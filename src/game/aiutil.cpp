// Small 2D vector helpers and stubs (0x80160B14-0x80160CE4), next to a 20-entry pointer list that nothing
// here uses any more. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/gamemode.h"
#include "game/v2.h"
#include "game/arrayref.h"

extern "C" {
double sqrt(double x);
void MemFreeType1(void* p);  // MemFree
}

u32 lbl_8055E2C8 = ARGB(0xFF, 0xFF, 0, 0);
struct PtrList : ArrayRef<void*> {
    PtrList(void) : ArrayRef<void*>(storage, 20) {}
    void* storage[20];
};

PtrList lbl_8042FD84;

static inline f32 Len(f32 x, f32 y) { return sqrt(x * x + y * y); }

extern "C" {

void fn_80160B14(void* p) { MemFreeType1(p); }

void NormalizeVector(V2* v) {
    f32 inv = 1.0f / Len(v->x, v->y);
    v->x *= inv;
    v->y *= inv;
}

void CalculateVectorDifference(V2* r, const V2* a, const V2* b) {
    f32 x = a->x - b->x;
    f32 y = a->y - b->y;
    r->x = x;
    r->y = y;
}

void ScaleVector2f(V2* r, const V2* a, f32 s) {
    f32 x = a->x * s;
    f32 y = a->y * s;
    r->x = x;
    r->y = y;
}

void AddVector2D(V2* r, const V2* a, const V2* b) {
    f32 x = a->x + b->x;
    f32 y = a->y + b->y;
    r->x = x;
    r->y = y;
}

f32 CalculateDistanceSquared(const V2* a, const V2* b) {
    V2C d(a->x - b->x, a->y - b->y);
    return d.x * d.x + d.y * d.y;
}

int GameMode::IsDone(void) const { return 0; }

f32 GameMode::GetIntroTime(void) { return 5.0f; }

void GameMode::DrawEffects(void) {}

}  // extern "C"
