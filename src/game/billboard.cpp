// Camera-facing billboard quads: emits the four corners of a quad along the
// camera's right/up axes, optionally mirrored.
// One helper, DrawBillboardQuad, used by effects drawing. Talks to: tristrip (vertex output).
#include "game/common.h"
#include "game/tristrip.h"
#include "game/mrender.h"
#include "game/moduletag.h"
#include "game/vec3_inl.h"
#include "game/billboard.h"


// Dust marks request four vertices each. The strip always starts successfully and ignores the requested size.
int BeginBillboards(int n) { return BeginTriStrip(n * 4); }

// Flushes the last dust quads and leaves strip mode even if a full batch already flushed during drawing.
void EndBillboards(void) { EndTriStrip(); }

// Adds a camera-facing quad to the tri strip: corners at (x, y, z) +/- size along the camera's rot.x and rot.y,
// u and v 0 or 1, all in color; flags & 1 mirrors it left-right and flags & 2 top-bottom.
void DrawBillboardQuad(u32 color, u32 flags, f32 size, f32 x, f32 y, f32 z) {
    ValVec3 pos;
    ValMatrix* right;
    ValMatrix* up;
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
        AddScaledVec3(&corner, pos, right->rot.x, horizontal_offset);
        f32 vertical_offset = size * ((-2.0f * v + 1.0f) * sign[flags & 2]);
        AddScaledVec3(&corner, corner, up->rot.y, vertical_offset);
        if (AddStripVertex(corner.x, corner.y, corner.z, u, v, color, i >= 2)) {
            break;
        }
    }
}
