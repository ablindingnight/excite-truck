// Ground queries (0x801E9C84-0x801EA1FC): height, surface point and normal lookups on the track
// collision mesh, with optional surface-flags and material outputs. Names are guesses.
// Main functions: GetGroundAt, SnapToGroundWithHint.
// Talks to: heightfld; used widely by physics, cameras and effects.
#include "game/common.h"
#include "game/floatops.h"
#include "game/ground.h"
#include "game/heightfld.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"

extern "C" {

}

extern const s16 kAnimObjectInitialFlags = -2;  // initial signed surface state for animation slots


extern "C" {

int ProjectToGroundPlane(const ValVec3* from, const ValVec3* at, ValVec3* outPos, ValVec3* outNormal, s16* flags,
                         s32* material, f32 maxDist) {
    ValVec3 ground_pos = *from;
    ValVec3 n;
    ValVec3 d;
    f32 dist;
    if (!ProjectToGround(flags, from, &ground_pos, &n, material)) {
        return 0;
    }
    d.x = at->x - ground_pos.x;
    d.y = at->y - ground_pos.y;
    d.z = at->z - ground_pos.z;
    dist = PSVECDotProduct(&n, &d);
    if (FAbs(dist) < maxDist) {
        f32 t = -dist;
        outPos->x = at->x + n.x * t;
        outPos->y = at->y + n.y * t;
        outPos->z = at->z + n.z * t;
        outNormal->x = n.x;
        outNormal->y = n.y;
        outNormal->z = n.z;
        return 1;
    }
    return 0;
}

void ResetGroundHint(s16* flags) { *flags = -1; }


f32 GroundUpdateHeightHint(s16* flags, f32 x, f32 z) { return GetGroundHeightWithHint(flags, x, z); }

void BeginProfileZone(const char*, const char*) {}

void EndProfileZone(void) {}

f32 GetGroundHeightWithHint(s16* flags, f32 x, f32 z) {
    ValV3 p(x, 0.0f, z);
    ValVec3 out;
    if (ProjectToGround(flags, &p, &out, 0, 0)) {
        return out.y;
    }
    return 0.0f;
}

int SnapToGroundWithHint(s16* flags, ValVec3* pos) {
    ValVec3 from = *pos;
    return ProjectToGround(flags, &from, pos, 0, 0);
}

int GetGroundAt(s16* flags, ValVec3* pos, ValVec3* normal, s32* material) {
    ValVec3 from = *pos;
    return ProjectToGround(flags, &from, pos, normal, material);
}

int QueryGroundAt(s16* flags, ValVec3* pos, ValVec3* normal, s32* material, f32 x, f32 z) {
    ValVec3 from;
    from.Set(x, pos->y, z);
    return ProjectToGround(flags, &from, pos, normal, material);
}

int ProjectPointToGround(s16* flags, const ValVec3* at, ValVec3* outPos, ValVec3* outNormal, s32* material,
                         f32 maxDist) {
    ValVec3 probe_pos;
    f32 z;
    f32 y;
    f32 x;
    x = at->x;
    y = at->y;
    z = at->z;
    probe_pos.Set(x, y - (0.5f + maxDist), z);
    if (ProjectToGroundPlane(&probe_pos, at, outPos, outNormal, flags, 0, maxDist)) {
        probe_pos.x = outPos->x;
        probe_pos.y = outPos->y;
        probe_pos.z = outPos->z;
        if (ProjectToGroundPlane(&probe_pos, at, outPos, outNormal, flags, material, maxDist)) {
            return 1;
        }
    }
    return 0;
}

f32 GetGroundHeightKeepHint(const s16* flags, f32 x, f32 z) {
    s16 h = *flags;
    ValV3 p(x, 0.0f, z);
    ValVec3 out;
    if (ProjectToGround(&h, &p, &out, 0, 0)) {
        return out.y;
    }
    return 0.0f;
}

int SnapToGroundKeepHint(const s16* flags, ValVec3* pos) {
    s16 h = *flags;
    ValVec3 from = *pos;
    pos->y = 0.0f;
    return ProjectToGround(&h, &from, pos, 0, 0);
}

int GetGroundAtXZ(const s16* flags, ValVec3* pos, ValVec3* normal, s32* material, f32 x, f32 z) {
    s16 h = *flags;
    ValVec3 from;
    from.Set(x, pos->y, z);
    return ProjectToGround(&h, &from, pos, normal, material);
}

f32 GetGroundHeightNoHint(f32 x, f32 z) {
    ValV3 p(x, 0.0f, z);
    ValVec3 out;
    if (ProjectToGround(0, &p, &out, 0, 0)) {
        return out.y;
    }
    return 0.0f;
}

int SnapToGround(ValVec3* pos) {
    ValVec3 from = *pos;
    return ProjectToGround(0, &from, pos, 0, 0);
}

int GetGroundPointAndNormal(ValVec3* pos, ValVec3* normal, s32* material) {
    ValVec3 from = *pos;
    return ProjectToGround(0, &from, pos, normal, material);
}

void BeginHeightDeforms(void) { ResetHeightDeforms(); }

void EndHeightDeforms(void) { ClearHeightDeforms(); }

void GetGroundHeightAt(f32 x, f32 z, f32* y, int fixed) { AddHeightDeform(y, fixed != 0, x, z); }

void UpdateHeightDeforms(void) { ApplyHeightDeforms(); }

}  // extern "C"
