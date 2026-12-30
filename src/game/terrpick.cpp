// Terrain picking: a set of stub hooks, plus the screen-to-terrain pick that
// walks a ray from the camera until it lands on the ground.
#include "game/terrpick.h"
#include "game/vec3_inl.h"

struct RaceSetup;
#include "game/vidsetup.h"
#include "game/mrender.h"
#include "game/common.h"
#include "game/floatops.h"
#include "game/ground.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/halfblack.h"
#include "game/units.h"
#include "game/mathutil.h"
#include <revolution/MTX/vec.h>


// The track object class (trackobj.cpp); its default Props/Draw slots are defined here.
#include "game/objdesc.h"



f32 GetRaceWallTextureHeight(void) { return 16.0f; }
void TerrainPickEnd(void) {}
void TerrainPickBegin(void) {}
f32 GetTerrainPickDistanceBias(void) { return 0.0f; }
void OnTrackAnimsAndSoundsUpdated(void) {}
void TerrEditModeEnter(void) {}
void TerrEditModeLeave(void) {}
void TerrEditModeUpdate(void) {}
void TerrEditModeDraw(void) {}
int TerrEditModeKey(int) { return 0; }
void TerrainPickObjectProps(void* editor_context, ValueNode* object_node, ValueNode* properties) {}
void OnObjectPlaced(ObjDesc* descriptor, PlacedObj* object) {}
void TerrainPickBeginObjects(RaceSetup* race) {}
void TerrainPickEndObjects(void) {}
int IsTerrainEditMode(void) { return 0; }
int IsTrackObjectsLoaded(void) { return 0; }

void ObjDesc::Props(void* p, PlacedObj* o) {}
void ObjDesc::Draw(const ValMatrix* f) const {}

int AreTreesEnabled(void) { return 1; }
void TerrainExcavateCell(s32, f32, f32) {}
void TerrainExcavateBegin(V2* min_corner, V2* max_corner) {}
void TerrainExcavateEnd(void) {}
void TerrainPickAfterSolLoad(void) {}

// Finds the terrain under screen point (sx, sy); returns 0 when there is none.
int PickTerrainAtScreen(ValVec3* out, ValVec3* outNormal, s16* ground_hint, const ValMatrix* cam, int sx, int sy) {
    ValVec3 dir;
    ValVec3 hit;
    ValVec3 normal;
    ValVec3 p;
    s32 info;
    s16 local_hint[2];
    // Build a unit ray from the screen center offsets, reversing screen Y along the camera's up axis.
    int halfW = gScreenWidth / 2;
    f32 depth = halfW / gProjectionScale;
    ScaleVector(&dir, cam->rot.z, depth);
    f32 dx = sx - halfW;
    dir.AddScaled(cam->rot.x, dx);
    f32 dy = -(f32)(sy - gScreenHeight / 2);
    dir.AddScaled(cam->rot.y, dy);
    PSVECNormalize(&dir, &dir);
    if (ground_hint == NULL) {
        ground_hint = local_hint;
    }
    // Advance in steps of 10 until the first retreat. From then on, halve the step on every move in either direction.
    f32 step = 10.0f;
    f32 dist = step;
    int fail;
    int halved = 0;
    do {
        AddScaledVec3(&p, cam->pos, dir, dist);
        hit = p;
        int back = 0;
        ResetGroundHint(ground_hint);
        fail = !GetGroundAt(ground_hint, &hit, &normal, &info);
        if (!fail) {
            if (hit.y > p.y) {
                back = 1;
            } else if (FAbs(hit.y - p.y) > In(1.0f)) {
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
