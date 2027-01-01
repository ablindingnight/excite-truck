// Ground checks tell trucks, cameras and effects how high the track is at a horizontal position.
// A full check reports whether it found ground and can give the surface normal and material.
// A request for just the height returns zero if there is no ground at that spot.
// Two ways to snap a point to the ground take a hint from an earlier search. Both ignore its old value.
// On a miss, the version that clears the hint leaves the point alone. The one keeping the hint sets height to zero.
// The sphere test measures perpendicular distance from the centre to the plane at the centre's X and Z. Only if that
// distance is below the limit does it project the centre onto the plane. It then tests the original centre against
// the ground plane at the projected point. Both distances must be below the same limit.
// Pickups and other objects can follow moving ground. At setup the game picks up to three terrain
// changes with the largest effect on height at that spot. Every physics tick, even when paused,
// the game updates the object's height using the current strength of those changes.
// Talks to: heightfld, world, phystask, sphcoll, carbody, camstate, betarace, pickup, trackobj, chunks.
#include "game/common.h"
#include "game/floatops.h"
#include "game/ground.h"
#include "game/heightfld.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"
#include "game/vec3_inl.h"


extern const s16 kAnimObjectInitialFlags = -2;  // initial signed surface state for animation slots


// Project the original point onto the plane at the ground sample, along the surface normal.
// Return one for success and give the projected point and normal only if the absolute distance to the
// plane is strictly below the limit.
int ProjectToGroundPlane(const ValVec3* from, const ValVec3* at, ValVec3* outPos, ValVec3* outNormal, s16* flags,
                         s32* material, f32 maxDist) {
    ValVec3 ground_pos = *from;
    ValVec3 n;
    ValVec3 d;
    f32 dist;
    if (!ProjectToGround(flags, from, &ground_pos, &n, material)) {
        return 0;
    }
    SubtractVec3(&d, *at, ground_pos);
    dist = PSVECDotProduct(&n, &d);
    if (FAbs(dist) < maxDist) {
        f32 t = -dist;
        AddScaledVec3(outPos, *at, n, t);
        *outNormal = n;
        return 1;
    }
    return 0;
}

// Marks a ground hint as unset with -1. The next projection clears the supplied value before sampling.
void ResetGroundHint(s16* flags) { *flags = -1; }


// Projects at the car's X and Z, leaving the hint zero. Setup discards the height. Packet playback is unused.
f32 GroundUpdateHeightHint(s16* flags, f32 x, f32 z) { return GetGroundHeightWithHint(flags, x, z); }

// Empty profiling hook before chunk updates and fire ring ground checks. It records neither label.
void BeginProfileZone(const char*, const char*) {}

// Empty profiling end hook, also called when a fire ring ground check fails early.
void EndProfileZone(void) {}

// Camera, editor and collision code project X and Z using a ground hint.
// The result is the ground height on success or zero on failure.
f32 GetGroundHeightWithHint(s16* flags, f32 x, f32 z) {
    ValV3 p(x, 0.0f, z);
    ValVec3 out;
    if (ProjectToGround(flags, &p, &out, 0, 0)) {
        return out.y;
    }
    return 0.0f;
}

// Ignores the incoming hint and zeros it if supplied. Updates height on a hit and returns whether it hit.
int SnapToGroundWithHint(s16* flags, ValVec3* pos) {
    ValVec3 from = *pos;
    return ProjectToGround(flags, &from, pos, 0, 0);
}

// Zeros supplied flags without reading them. Returns hit status. A hit sets height and optional normal and material.
int GetGroundAt(s16* flags, ValVec3* pos, ValVec3* normal, s32* material) {
    ValVec3 from = *pos;
    return ProjectToGround(flags, &from, pos, normal, material);
}

// Projects at the supplied X and Z, returning 1 with the ground position on success or 0 on failure.
int QueryGroundAt(s16* flags, ValVec3* pos, ValVec3* normal, s32* material, f32 x, f32 z) {
    ValVec3 from;
    from.Set(x, pos->y, z);
    return ProjectToGround(flags, &from, pos, normal, material);
}

// Project the point for sphere collision. First sample under it, then at the projected position.
// Both tests use the original point and the same strict distance limit. A failed second test
// leaves the first projection and normal in place. The second ground lookup can still write a material.
int ProjectPointToGround(s16* flags, const ValVec3* at, ValVec3* outPos, ValVec3* outNormal, s32* material,
                         f32 maxDist) {
    ValVec3 probe_pos;
    probe_pos = *at;
    probe_pos.y -= 0.5f + maxDist;
    if (ProjectToGroundPlane(&probe_pos, at, outPos, outNormal, flags, 0, maxDist)) {
        probe_pos = *outPos;
        if (ProjectToGroundPlane(&probe_pos, at, outPos, outNormal, flags, material, maxDist)) {
            return 1;
        }
    }
    return 0;
}

// Camera, car and sound queries sample ground height with a copy
// of the caller's hint. A failed projection gives zero.
f32 GetGroundHeightKeepHint(const s16* flags, f32 x, f32 z) {
    s16 h = *flags;
    ValV3 p(x, 0.0f, z);
    ValVec3 out;
    if (ProjectToGround(&h, &p, &out, 0, 0)) {
        return out.y;
    }
    return 0.0f;
}

// Saves the starting position, zeros the output Y and projects to the ground with a copy of the caller's hint.
int SnapToGroundKeepHint(const s16* flags, ValVec3* pos) {
    s16 h = *flags;
    ValVec3 from = *pos;
    pos->y = 0.0f;
    return ProjectToGround(&h, &from, pos, 0, 0);
}

// Projects from (x, pos->y, z) with a copy of the hint and forwards the normal and material outputs.
int GetGroundAtXZ(const s16* flags, ValVec3* pos, ValVec3* normal, s32* material, f32 x, f32 z) {
    s16 h = *flags;
    ValVec3 from;
    from.Set(x, pos->y, z);
    return ProjectToGround(&h, &from, pos, normal, material);
}

// Returns ground height without a hint, or zero if projection fails.
f32 GetGroundHeightNoHint(f32 x, f32 z) {
    ValV3 p(x, 0.0f, z);
    ValVec3 out;
    if (ProjectToGround(0, &p, &out, 0, 0)) {
        return out.y;
    }
    return 0.0f;
}

// Snaps the point's height to the ground without requesting flags, normal or material. Returns zero on a miss.
int SnapToGround(ValVec3* pos) {
    ValVec3 from = *pos;
    return ProjectToGround(0, &from, pos, 0, 0);
}

// Returns whether ground was found, updating height and optional normal and material on success without a hint.
int GetGroundPointAndNormal(ValVec3* pos, ValVec3* normal, s32* material) {
    ValVec3 from = *pos;
    return ProjectToGround(0, &from, pos, normal, material);
}

// Starts a world with an empty list of height adjustments for objects on deforming ground.
void BeginHeightDeforms(void) { ResetHeightDeforms(); }

// Drops all registered height adjustments at world shutdown without restoring earlier object heights.
void EndHeightDeforms(void) { ClearHeightDeforms(); }

// Keeps a height pointer if a morph contributes. A nonzero fixed flag measures the offset from current ground.
void AddGroundHeightDeform(f32 x, f32 z, f32* y, int fixed) { AddHeightDeform(y, fixed != 0, x, z); }

// Recomputes registered heights from their bases and terrain morph weights even when physics is paused.
void UpdateHeightDeforms(void) { ApplyHeightDeforms(); }
