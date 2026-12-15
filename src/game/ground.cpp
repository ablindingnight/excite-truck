// Ground queries (0x801E9C84-0x801EA1FC): height, surface point and normal lookups on the track
// collision mesh, with an optional cached triangle hint. Names are guesses.
// Main functions: GetGroundAt, SnapToGroundWithHint.
// Talks to: heightfld; used widely by physics, cameras and effects.
#include "game/common.h"
#include "game/ground.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include "game/plainvec.h"

extern "C" {
int ProjectToGround(s16* hint, const V3* pos, V3* outPos, V3* outNormal, int flags);
void ResetHeightDeforms(void);
void ClearHeightDeforms(void);
void AddHeightDeform(f32* out, int fixed, f32 x, f32 z);
void ApplyHeightDeforms(void);
}

extern const s16 kAnimObjectInitialFlags = -2;  // shared "no hint" value


extern "C" {

int ProjectToGroundPlane(const V3* from, const V3* at, V3* outPos, V3* outNormal, s16* hint, int flags, f32 maxDist) {
    V3 ground_pos = *from;
    V3 n;
    V3 d;
    f32 dist;
    if (!ProjectToGround(hint, from, &ground_pos, &n, flags)) {
        return 0;
    }
    d.x = at->x - ground_pos.x;
    d.y = at->y - ground_pos.y;
    d.z = at->z - ground_pos.z;
    dist = PSVECDotProduct(&n, &d);
    if ((f32)__fabs(dist) < maxDist) {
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

void ResetGroundHint(s16* hint) { *hint = -1; }


f32 GroundUpdateHeightHint(s16* hint, f32 x, f32 z) { return GetGroundHeightWithHint(hint, x, z); }

void BeginProfileZone(const char*, const char*) {}

void EndProfileZone(void) {}

f32 GetGroundHeightWithHint(s16* hint, f32 x, f32 z) {
    ValV3 p(x, 0.0f, z);
    V3 out;
    if (ProjectToGround(hint, &p, &out, 0, 0)) {
        return out.y;
    }
    return 0.0f;
}

int SnapToGroundWithHint(s16* hint, V3* pos) {
    V3 from = *pos;
    return ProjectToGround(hint, &from, pos, 0, 0);
}

int GetGroundAt(s16* hint, V3* pos, V3* normal, int flags) {
    V3 from = *pos;
    return ProjectToGround(hint, &from, pos, normal, flags);
}

int QueryGroundAt(s16* hint, V3* pos, V3* normal, int flags, f32 x, f32 z) {
    V3 from;
    from.Set(x, pos->y, z);
    return ProjectToGround(hint, &from, pos, normal, flags);
}

int ProjectPointToGround(s16* hint, const V3* at, V3* outPos, V3* outNormal, int flags, f32 maxDist) {
    V3 probe_pos;
    f32 z;
    f32 y;
    f32 x;
    x = at->x;
    y = at->y;
    z = at->z;
    probe_pos.Set(x, y - (0.5f + maxDist), z);
    if (ProjectToGroundPlane(&probe_pos, at, outPos, outNormal, hint, 0, maxDist)) {
        probe_pos.x = outPos->x;
        probe_pos.y = outPos->y;
        probe_pos.z = outPos->z;
        if (ProjectToGroundPlane(&probe_pos, at, outPos, outNormal, hint, flags, maxDist)) {
            return 1;
        }
    }
    return 0;
}

f32 GetGroundHeightKeepHint(const s16* hint, f32 x, f32 z) {
    s16 h = *hint;
    ValV3 p(x, 0.0f, z);
    V3 out;
    if (ProjectToGround(&h, &p, &out, 0, 0)) {
        return out.y;
    }
    return 0.0f;
}

int SnapToGroundKeepHint(const s16* hint, V3* pos) {
    s16 h = *hint;
    V3 from = *pos;
    pos->y = 0.0f;
    return ProjectToGround(&h, &from, pos, 0, 0);
}

int GetGroundAtXZ(const s16* hint, V3* pos, V3* normal, int flags, f32 x, f32 z) {
    s16 h = *hint;
    V3 from;
    from.Set(x, pos->y, z);
    return ProjectToGround(&h, &from, pos, normal, flags);
}

f32 GetGroundHeightNoHint(f32 x, f32 z) {
    ValV3 p(x, 0.0f, z);
    V3 out;
    if (ProjectToGround(0, &p, &out, 0, 0)) {
        return out.y;
    }
    return 0.0f;
}

int SnapToGround(V3* pos) {
    V3 from = *pos;
    return ProjectToGround(0, &from, pos, 0, 0);
}

int GetGroundPointAndNormal(V3* pos, V3* normal, int flags) {
    V3 from = *pos;
    return ProjectToGround(0, &from, pos, normal, flags);
}

void BeginHeightDeforms(void) { ResetHeightDeforms(); }

void EndHeightDeforms(void) { ClearHeightDeforms(); }

void GetGroundHeightAt(f32 x, f32 z, f32* y, int fixed) { AddHeightDeform(y, fixed != 0, x, z); }

void UpdateHeightDeforms(void) { ApplyHeightDeforms(); }

}  // extern "C"
