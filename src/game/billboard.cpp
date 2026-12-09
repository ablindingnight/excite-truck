// Camera-facing billboard quads (0x802CE860-0x802CE9FC): emits the four corners of a quad along the
// camera's right/up axes, optionally mirrored. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"

// Camera: common.h's PlainValMatrix.
extern "C" {
PlainValMatrix* GetCameraMatrix(void);
void BeginTriStrip(int n);
void EndTriStrip(void);
int AddStripVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int back);
}


extern "C" {

void BeginBillboards(int n) { BeginTriStrip(n * 4); }

void fn_802CE868(void) { EndTriStrip(); }

// NonMatching: float register numbering in the corner loop.
// Helper names unproven: vector steps as the target evaluates them.
static inline void AddScaledV3(ValVec3* o, const ValVec3* a, f32 s) {
    o->x += a->x * s;
    o->y += a->y * s;
    o->z += a->z * s;
}
static inline void MadV3(ValVec3* o, const ValVec3* a, const ValVec3* b, f32 s) {
    o->x = a->x + b->x * s;
    o->y = a->y + b->y * s;
    o->z = a->z + b->z * s;
}
void DrawBillboardQuad(u32 color, u32 flags, f32 size, f32 x, f32 y, f32 z) {
    ValVec3 pos;
    PlainValMatrix* right;
    PlainValMatrix* up;
    int i;
    right = GetCameraMatrix();
    up = GetCameraMatrix();
    f32 sign[3] = {1.0f, -1.0f, -1.0f};
    pos.x = x;
    pos.y = y;
    pos.z = z;
    for (i = 0; i < 4; i++) {
        f32 u = (i & 1) ? 1.0f : 0.0f;
        f32 v = (i & 2) ? 1.0f : 0.0f;
        f32 a = size * ((2.0f * u - 1.0f) * sign[flags & 1]);
        ValVec3 p;
        MadV3(&p, &pos, &right->basis.x, a);
        f32 b = size * ((1.0f + -2.0f * v) * sign[flags & 2]);
        AddScaledV3(&p, &up->basis.y, b);
        if (AddStripVertex(p.x, p.y, p.z, u, v, color, i >= 2)) {
            break;
        }
    }
}

}  // extern "C"
