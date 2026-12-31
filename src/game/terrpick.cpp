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



// For a loaded race wall model, subtract one from the vertical texture offset per 16 units of view car height.
f32 GetRaceWallTextureHeight(void) { return 16.0f; }
// Empty terrain picking shutdown hook called before the far terrain models are released.
void TerrainPickEnd(void) {}
// Empty terrain picking startup hook called near the end of world setup.
void TerrainPickBegin(void) {}
// Adds no extra distance bias. Ground visibility still counts the camera's height above ten units off the ground.
f32 GetTerrainPickDistanceBias(void) { return 0.0f; }
// Empty hook after the track animation and sound loops. It runs even when both lists are empty.
void OnTrackAnimsAndSoundsUpdated(void) {}
// Unused terrain editor entry hook. It would do nothing when switching to mode 13.
void TerrEditModeEnter(void) {}
// Unused terrain editor exit hook. It has no state to release on a mode change.
void TerrEditModeLeave(void) {}
// Unused terrain editor update hook. It would do nothing on each editor tick.
void TerrEditModeUpdate(void) {}
// Unused terrain editor drawing hook. It submits no graphics.
void TerrEditModeDraw(void) {}
// Unused terrain editor key handler. Returns zero for every key, leaving it unhandled.
int TerrEditModeKey(int) { return 0; }
// Unused property hook. Ignores the editor context, placed object's node and property table.
void TerrainPickObjectProps(void* editor_context, ValueNode* object_node, ValueNode* properties) {}
// Empty placement hook for flag 1. Receives the original descriptor and parent placement after sibling creation.
void OnObjectPlaced(ObjDesc* descriptor, PlacedObj* object) {}
// Empty hook between track object property setup and registration of the visibility handler.
void TerrainPickBeginObjects(RaceSetup* race) {}
// Empty hook after removal of the object visibility handler and before the collision builder is deleted.
void TerrainPickEndObjects(void) {}
// Keeps terrain editing off. Races start in race mode and single-player events skip the editor's reload loop.
int IsTerrainEditMode(void) { return 0; }
// Reports false regardless of prior loads, so each request to ensure track objects are loaded calls LoadTrackObjects.
int IsTrackObjectsLoaded(void) { return 0; }

// Unused default property method. Leaves the editor context and placement untouched.
void ObjDesc::Props(void* p, PlacedObj* o) {}
// Unused default object drawing method. Ignores the placement frame and submits no model.
void ObjDesc::Draw(const ValMatrix* f) const {}

// Lets the ordinary tree pass and the far billboard pass proceed. Each still needs trees to draw.
int AreTreesEnabled(void) { return 1; }
// Unused excavation cell hook. Ignores the brush weight and converted world coordinates.
void TerrainExcavateCell(s32, f32, f32) {}
// Unused excavation setup hook. Ignores the two corners of the brush area.
void TerrainExcavateBegin(V2* min_corner, V2* max_corner) {}
// Unused excavation finish hook. Does nothing after the brush cell loop.
void TerrainExcavateEnd(void) {}
// Empty hook after the track.sol lookup and before the pass over static objects still missing a volume.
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
