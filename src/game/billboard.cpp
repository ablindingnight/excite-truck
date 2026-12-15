// Camera-facing billboard quads (0x802CE860-0x802CE9FC): emits the four corners of a quad along the
// camera's right/up axes, optionally mirrored. Names are guesses.
// One helper, DrawBillboardQuad, used by effects drawing. Talks to: tristrip (vertex output).
#include "game/common.h"
#include "game/tristrip.h"
#include "game/mrender.h"
#include "game/tadds.h"
#include "game/tscale.h"
#include "game/moduletag.h"

// Camera: common.h's PlainValMatrix.


extern "C" {

int BeginBillboards(int n) { return BeginTriStrip(n * 4); }

void EndBillboards(void) { EndTriStrip(); }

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
        f32 horizontal_offset = size * ((2.0f * u - 1.0f) * sign[flags & 1]);
        ValVec3 corner;
        TAddS(&corner, &pos, &right->basis.x, horizontal_offset);
        f32 vertical_offset = size * ((1.0f + -2.0f * v) * sign[flags & 2]);
        TAddSTo(&corner, &up->basis.y, vertical_offset);
        if (AddStripVertex(corner.x, corner.y, corner.z, u, v, color, i >= 2)) {
            break;
        }
    }
}

}  // extern "C"
