// Camera-facing billboard quads (0x802CE860-0x802CE9FC): emits the four corners of a quad along the
// camera's right/up axes, optionally mirrored. Names are guesses.
// One helper, DrawBillboardQuad, used by effects drawing. Talks to: tristrip (vertex output).
#include "game/common.h"
#include "game/tadds.h"
#include "game/tscale.h"
#include "game/moduletag.h"

// Camera: common.h's PlainValMatrix.
extern "C" {
PlainValMatrix* GetCameraMatrix(void);
int BeginTriStrip(int n);
void EndTriStrip(void);
int AddStripVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int back);
}


extern "C" {

int BeginBillboards(int n) { return BeginTriStrip(n * 4); }

void fn_802CE868(void) { EndTriStrip(); }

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
        TAddS(&p, &pos, &right->basis.x, a);
        f32 b = size * ((1.0f + -2.0f * v) * sign[flags & 2]);
        TAddSTo(&p, &up->basis.y, b);
        if (AddStripVertex(p.x, p.y, p.z, u, v, color, i >= 2)) {
            break;
        }
    }
}

}  // extern "C"
