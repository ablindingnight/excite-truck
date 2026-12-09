// Terrain picking (0x80203FE0-0x80204330): a set of stub hooks, plus the screen-to-terrain pick that
// walks a ray from the camera until it lands on the ground. Names are guesses apart from the message.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/units.h"
#include "game/mathutil.h"
#include <revolution/MTX/vec.h>

extern "C" {
void DebugPrint(const char* fmt, ...);  // debug print
void ResetGroundHint(s16* h);
int GetGroundAt(s16* h, ValVec3* pos, ValVec3* normal, void* info);
extern s32 gScreenWidth;  // screen width
extern s32 gScreenHeight;  // screen height
extern f32 gProjectionScale;  // projection scale
}

// The track object class (trackobj.cpp); its default Props/Draw slots are defined here.
#include "game/objdesc.h"

// PickCam: common.h's PlainValMatrix.


extern const u32 lbl_8055ED28 = ARGB(0xFF, 0xFF, 0, 0);
u32 lbl_8055ED2C = ARGB(0x7F, 0, 0, 0);

extern "C" {

f32 fn_80203FE0(void) { return 16.0f; }
void fn_80203FE8(void) {}
void fn_80203FEC(void) {}
f32 fn_80203FF0(void) { return 0.0f; }
void fn_80203FF8(void) {}
void fn_80203FFC(void) {}
void fn_80204000(void) {}
void fn_80204004(void) {}
void fn_80204008(void) {}
int fn_8020400C(int) { return 0; }
void fn_80204014(void*, void*, void*) {}
void fn_80204018(void*, void*) {}
void fn_8020401C(void*) {}
void fn_80204020(void) {}
int fn_80204024(void) { return 0; }
int fn_8020402C(void) { return 0; }
}  // extern "C"

void ObjDesc::Props(void* p, PlacedObj* o) {}
void ObjDesc::Draw(const PlainValMatrix* f) const {}

extern "C" {
int fn_8020403C(void) { return 1; }
void fn_80204044(s32, f32, f32) {}
void fn_80204048(void*, void*) {}
void fn_8020404C(void) {}
void fn_80204050(void) {}

// Finds the terrain under screen point (sx, sy); returns 0 when there is none.
int PickTerrainAtScreen(ValVec3* out, ValVec3* outNormal, s16* hint, const PlainValMatrix* cam, int sx, int sy) {
    ValVec3 dir;
    ValVec3 hit;
    ValVec3 normal;
    ValVec3 p;
    u32 info;
    s16 localHint[2];
    int halfW = gScreenWidth / 2;
    f32 depth = halfW / gProjectionScale;
    dir.x = cam->basis.z.x * depth;
    dir.y = cam->basis.z.y * depth;
    dir.z = cam->basis.z.z * depth;
    f32 dx = sx - halfW;
    dir.x += cam->basis.x.x * dx;
    dir.y += cam->basis.x.y * dx;
    dir.z += cam->basis.x.z * dx;
    f32 dy = -(f32)(sy - gScreenHeight / 2);
    dir.x += cam->basis.y.x * dy;
    dir.y += cam->basis.y.y * dy;
    dir.z += cam->basis.y.z * dy;
    PSVECNormalize((const Vec*)&dir, (Vec*)&dir);
    if (hint == NULL) {
        hint = localHint;
    }
    f32 step = 10.0f;
    f32 dist = step;
    int fail;
    int halved = 0;
    do {
        p.x = cam->origin.x + dir.x * dist;
        p.y = cam->origin.y + dir.y * dist;
        p.z = cam->origin.z + dir.z * dist;
        hit = p;
        int back = 0;
        ResetGroundHint(hint);
        fail = !GetGroundAt(hint, &hit, &normal, &info);
        if (!fail) {
            if (hit.y > p.y) {
                back = 1;
            } else if ((f32)__fabs(hit.y - p.y) > In(1.0f)) {
                if (halved) {
                    step *= 0.5f;
                }
                dist += step;
            } else {
                break;
            }
        } else {
            back = 1;
        }
        if (back) {
            step *= 0.5f;
            halved = 1;
            dist -= step;
        }
        if (dist > 1e7f) {
            fail = 1;
            DebugPrint("TERRAIN SYSTEM IS LYING: no terrain is really at %.2f, %.2f", p.x, p.z);
            break;
        }
    } while (step > 0.01f);
    if (!fail) {
        *out = hit;
        if (outNormal) {
            *outNormal = normal;
        }
    }
    return !fail;
}


}  // extern "C"

// NonMatching: the sinit is one of the epilogue-scheduled kind.
