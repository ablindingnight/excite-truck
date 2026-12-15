// Physics camera (0x80270B00-0x80273B4C): the camera definitions file ("camera3.val") with its
// cam/radius/group/event/fov/shakey/rumble fields, camera region lookup ("find_best_region"),
// pit-mode checks and the angle/range helpers. Names are guesses apart from the strings.
// Also the TV camera views. Talks to: cammgr, camstate, namedcam, idealline, ground, res.
#include "game/matrixutil.h"
#include <stdio.h>

#include "game/common.h"
#include "game/physreplay.h"
#include "game/physics.h"
#include "game/random.h"
#include "game/kernel.h"
#include "game/res.h"
#include "game/ground.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/raceopts.h"
#include <revolution/MTX/vec.h>
#include "game/camrect.h"
#include "game/camrec.h"
#include "game/idealline.h"
#include "game/deity.h"
#include "game/math_types.h"
#include "game/rotvec.h"
#include <string.h>
#include <math.h>
#include "game/mathutil.h"


// A position on a camera path: the segment and how far along it.
#include "game/ilpos.h"

extern "C" {
ILPos convert_meters_to_ilpos(LineFollower* follower, f32 distance);  // idealline: returns the ILPos by value
void TileCamRegionLongitudes(LineFollower* line, u32 id);
void LoadCameraFile(const char* path);
void UpdateTvCamera(int mode, CamRec* p);
}

void operator delete(void* p);

// One selectable camera view.
// Unit-local (port ODR: other units define a different CamView).
namespace {
struct CamView {
    s32 type;       // offset 0x0
    u8 pad4[0x4];
    f32 off[3];     // offset 0x8, mount offset in the car frame
    f32 rot[3];     // offset 0x14, rotation vector (degrees)
    f32 fov;        // offset 0x20 (degrees)
    u8 b24;         // offset 0x24
    u8 b25;         // offset 0x25
    u8 pad26[0x2];
};
}  // namespace

const char* gTvCameraSetNames[3] = {"TV Set 1", "TV Set 2", "TV Set 3"};

// TvCamera::type, named by gCameraTypeNames. kTvCamMax is the not-found value. TvCamera::Load turns the
// aliases R_FIXED and S_PAN/S_ZOOM/S_CLOSEUP into their base type plus a rumble or shakey flag.
enum TvCameraType {
    kTvCamFixed = 0,
    kTvCamPan = 1,
    kTvCamZoom = 2,
    kTvCamCloseup = 3,
    kTvCamChase = 4,
    kTvCamInCar = 5,
    kTvCamTwirl = 6,
    kTvCamWheel = 7,
    kTvCamRevWheel = 8,
    kTvCamButt = 9,
    kTvCamHeli = 10,
    kTvCamMax = 11,  // not found
    kTvCamRFixed = 12,  // FIXED + rumble
    kTvCamSPan = 13,  // PAN + shakey
    kTvCamSZoom = 14,
    kTvCamSCloseup = 15,
    kTvCamHood = 16,
    kTvCamFlycam = 17,
    kTvCamReportMe = 18
};

// TvCamera::flags, built by TvCamera::Load from the camera file's keys.
enum TvCameraFlags {
    kTvCamFunkyFov = 0x1,   // funky_fov
    kTvCamShakey = 0x2,     // shakey
    kTvCamRumble = 0x4,     // rumble
    kTvCamFocusBlur = 0x8   // focus_blur
};

// Camera type names, indexed by type (see GetCameraTypeIndex).
const char* gCameraTypeNames[19] = {
    "FIXED", "PAN", "ZOOM", "CLOSEUP", "CHASE", "IN_CAR", "TWIRL", "WHEEL", "REV_WHEEL", "BUTT",
    "HELI", "MAX", "R_FIXED", "S_PAN", "S_ZOOM", "S_CLOSEUP", "HOOD", "FLYCAM", "REPORT_ME",
};

// DUMP_DATA gCamCycleViews {s32,u8[4],f32[3],f32[3],f32,u8,u8,u8[2]}
CamView gCamCycleViews[8] = {
#include "dumpdata/gCamCycleViews.inc"
};

f32 gCamFocusDistance = -1.0f;  // focus distance override (< 0: use the target)

class RegionSphere;

// One camera region record (its vptr follows the data).
class CamRegion {
public:
public:
    RegionSphere* cam;  // offset 0x0, null when unused
    f32 longitudes[4]; // offset 0x4; two consecutive real low/high windows
    u8 dual;         // offset 0x14, second window in use
    u8 pad15[0x3];

    CamRegion(void) { cam = 0; }
    virtual ~CamRegion(void);  // vptr at 0x18
    virtual int Weight(CarBody* car, f32* weight, int type);
    virtual void Prepare(LineFollower* line);
};

// Array name/original source representation unproven; exact physical extent required.
typedef char RegionLongitudeExtentMustRemain28[(sizeof(CamRegion) == 0x1C) ? 1 : -1];

// A "region_sphere" table from the camera file (0x60); camera regions point at these.
class RegionSphere {
public:
    RegionSphere(void) { Reset(); }
    void Reset(void);
    int Load(ValueNode* node);
    f32 pos[3];       // offset 0x0, location_x/y/z
    f32 radius;       // offset 0xC
    u32 events[2];    // offset 0x10, event types the region applies to (bit per type)
    s32 cameras[16];  // offset 0x18, TV camera indices
    s32 cameraCount;  // offset 0x58
    s32 group;        // offset 0x5C
};

// A TV camera: one "cam" table from the camera file (0x60).
class TvCamera {
public:
    TvCamera(void) {}
    ~TvCamera(void) {}
    int Load(ValueNode* node);
    ValVec3 pos;      // offset 0x0, x/y/z
    ValVec3 ex;       // offset 0xC, ex_1..ex_3
    f32 fov;         // offset 0x18
    u8 moves;        // offset 0x1C, has an "_a" end pose
    u8 flags;        // offset 0x1D, 1 funky_fov, 2 shakey, 4 rumble, 8 focus_blur
    u8 pad1E[2];
    ValVec3 from;     // offset 0x20
    ValVec3 to;       // offset 0x2C, x_a/y_a/z_a
    ValVec3 exFrom;   // offset 0x38
    ValVec3 exTo;     // offset 0x44, ex_1_a..ex_3_a
    f32 fovFrom;     // offset 0x50
    f32 fovTo;       // offset 0x54, new_fov_a / fov_a
    s32 type;        // offset 0x58
    u8 pad5C[4];
};

// A camera cycle: how many views it has and which one is current.
struct CamCycle {
    u8 pad0[0x4];   // offset 0x0
    s32 first;      // offset 0x4, index of the first view in gCamCycleViews
    s32 count;      // offset 0x8
    s32 cur;        // offset 0xC
    u8 pad10[0x4];  // offset 0x10
};


f32 gTvCameraMinFov = DegToRad(18.75f);
f32 gTvCameraMaxFov = DegToRad(112.5f);
s32 gTvCameraCount;  // TV camera count
s32 gLastTvCameraType;  // last TV camera type
s32 gCamRegionSphereCount;  // region spheres loaded
s32 gCamRegionCount;  // regions prepared
u8 gCameraCycleRequested;
static CamCycle gCamCycles[5];
static TvCamera gTvCameras[200];
static RegionSphere gCamRegionSpheres[32];
static CamRegion gCamRegions[32];
extern "C" const f32 kRegionEpsilonSq;
extern "C" u8 gCamRegionsUseLongitude;
extern "C" f32 gCamRegionLongitude;

extern "C" int CameraModeToCycleIndex(int x);


extern "C" {

void CamRegionPrint(const char* fmt, ...) {}

u32 GetCurrentEventType(void) { return GetWorldRaceOpts()->type; }

void ResetCamRegions(void) {
    for (int i = 0; i < 32; i++) {
        gCamRegions[i].cam = 0;
    }
    gCamRegionCount = 0;
}


// Collects the camera regions usable for this event; falls back to region 0.
void PrepareCameraRegions(LineFollower* line, u32 flags) {
    ResetCamRegions();
    if (gCamRegionSphereCount) {
        RegionSphere* cam;
        u8 check = (flags >> 8) & 1;
        gCamRegionsUseLongitude = check;
        CamRegionPrint("Preparing regions (%d)", gCamRegionSphereCount);
        cam = gCamRegionSpheres;
        for (int i = 0; i < gCamRegionSphereCount; i++) {
            CamRegionPrint("  Region %d:", i);
            CamRegionPrint("  ...is ok for event type");
            CamRegion* r = &gCamRegions[gCamRegionCount];
            r->cam = cam;
            if (check) {
                r->CamRegion::Prepare(line);
            }
            gCamRegionCount++;
            cam++;
        }
        if (!gCamRegionCount) {
            CamRegionPrint("Found no regions!  Using only region 0");
            gCamRegions[0].cam = gCamRegionSpheres;
            if (check) {
                gCamRegions[0].Prepare(line);
            }
            gCamRegionCount = 1;
        }
    }
}

int camera_group_to_line_mode(int x) {
    switch (x) {
    case 0:
        return 1;
    case 1:
        return 2;
    default:
        return 0;
    }
}

// View name unproven; layout follows the actual 8-byte stack records passed to qsort.
// A view into a camera track's angle window; `alt` selects the second window.
struct AngleRef {
    CamRegion* track;  // actual owner of the four heading-window fields
    u8 alt;     // offset 0x4
};

int CompareAngleRefs(const void* a, const void* b) {
    f32* pb;
    f32* pa;
    if (((const AngleRef*)b)->alt) {
        pb = &((const AngleRef*)b)->track->longitudes[2];
    } else {
        pb = &((const AngleRef*)b)->track->longitudes[0];
    }
    if (((const AngleRef*)a)->alt) {
        pa = &((const AngleRef*)a)->track->longitudes[2];
    } else {
        pa = &((const AngleRef*)a)->track->longitudes[0];
    }
    return (s32)(*pa - *pb);
}

static inline f32* AngleLo(AngleRef* angle_ref) { return angle_ref->alt ? &angle_ref->track->longitudes[2] : &angle_ref->track->longitudes[0]; }
static inline f32* AngleHi(AngleRef* angle_ref) { return angle_ref->alt ? &angle_ref->track->longitudes[3] : &angle_ref->track->longitudes[1]; }


// Meets two adjacent windows halfway: a's end and b's start become their midpoint (mod wrap).
void MeetAdjacentAngleWindows(AngleRef* a, AngleRef* b, f32 wrap) {
    f32 hi = *AngleHi(a);
    f32 lo = *AngleLo(b);
    if (hi < *AngleLo(a)) {
        hi += wrap;
    }
    if (lo < *AngleLo(a)) {
        lo += wrap;
    }
    f32 v = *AngleLo(a);
    f32 mid = 0.5f * (hi + lo);
    v = v > mid ? v : mid;
    if (v >= wrap) {
        v -= wrap;
    }
    *AngleHi(a) = v;
    *AngleLo(b) = v;
}

void qsort(void* base, u32 n, u32 size, int (*cmp)(const void*, const void*));

// Collects the usable regions for `line` (PrepareCameraRegions), then (when id bit 8 is set) makes each camera group's
// heading windows tile the full circle: sorted by start, neighbours meet halfway.
void TileCamRegionLongitudes(LineFollower* line, u32 id) {
    AngleRef refs[64];
    PrepareCameraRegions(line, id);
    if (id & 0x100) {
        for (int g = 0; g < 3; g++) {
            int n = 0;
            int i;
            for (i = 0; i < gCamRegionCount; i++) {
                if (g == camera_group_to_line_mode(gCamRegions[i].cam->group)) {
                    refs[n].track = &gCamRegions[i];
                    refs[n].alt = 0;
                    if (gCamRegions[i].dual) {
                        n++;
                        refs[n].track = refs[n - 1].track;
                        refs[n].alt = 1;
                    }
                    n++;
                }
            }
            if (n > 0) {
                qsort(refs, n, sizeof(AngleRef), CompareAngleRefs);
                f32 wrap = line->line->len[g];
                for (i = 0; i < n - 1; i++) {
                    MeetAdjacentAngleWindows(&refs[i], &refs[i + 1], wrap);
                }
                MeetAdjacentAngleWindows(&refs[n - 1], &refs[0], wrap);
            }
        }
        CamRegionPrint("Region longitudes: (%d)", gCamRegionCount);
        int i;
        CamRegion* r = gCamRegions;
        for (i = 0; i < gCamRegionCount; i++) {
            CamRegionPrint("  %2d: %.3f  %.3f", i, r->longitudes[0], r->longitudes[1]);
            if (r->dual) {
                CamRegionPrint(" +%2d: %.3f  %.3f", i, r->longitudes[2], r->longitudes[3]);
            }
            r++;
        }
    }
}

ILPos DecodePackedLinePosition(const LineFollower* follower, u32 packed_position);  // idealline: returns the ILPos by value
u32 GetAbsoluteIlpos(LineFollower* follower, const ILPos* position);

// find_best_region: the camera record (index into gCamRegionSpheres) whose region suits `car` best for
// camera group `type` (-1 = any); regions that do not apply still win over nothing if their camera
// is enabled.
int find_best_region(CarBody* car, int type) {
    f32 best = -1.0f;
    f32 altBest = -1.0f;
    CamRegion* r;
    int found = 0;
    int foundAlt = 0;
    int bestIdx = -1;
    int altIdx = -1;
    if (gCamRegionsUseLongitude) {
        IdealFollower* track = ((DeityCar*)car->src)->Ideal();
        f32* heading = &gCamRegionLongitude;
        if (IsPhysicsPacketPlayback()) {
            ILPos pos = DecodePackedLinePosition(track, car->ilpos);
            *heading = pos.seg->dist + pos.seg->len * pos.t;
        } else {
            ILPos pos = DecodePackedLinePosition(track, GetAbsoluteIlpos(track, &track->il));
            *heading = pos.seg->dist + pos.seg->len * pos.t;
        }
    }
    r = gCamRegions;
    for (int i = 0; i < gCamRegionCount; i++) {
        f32 w = 0.0f;
        if (r->CamRegion::Weight(car, &w, type)) {
            if (!found || best < w) {
                best = w;
                bestIdx = i;
                found = 1;
            }
        } else if (!found) {
            if ((!foundAlt || altBest < w) && r->cam->cameraCount) {
                altBest = w;
                altIdx = i;
                foundAlt = 1;
            }
        }
        r++;
    }
    if (!found) {
        found = foundAlt;
        bestIdx = altIdx;
    }
    if (!found) {
        if (type != -1) {
            static bool warnedGroups;
            if (!warnedGroups) {
                warnedGroups = true;
                DebugPrint("%s", "find_best_region: didn't find any, trying all groups...");
            }
            return find_best_region(car, -1);
        }
        static bool warnedAny;
        if (!warnedAny) {
            warnedAny = true;
            DebugPrint("%s", "find_best_region: didn't find any with CG_ANY?!?");
        }
        return -1;
    }
    return (u32)((u8*)gCamRegions[bestIdx].cam - (u8*)gCamRegionSpheres) / sizeof(RegionSphere);
}

void ClearNamedCams(void);
int ReadNamedCameraBlock(ValueNode* reader);  // named camera table (namedcam.cpp)
void InitDefaultNamedCams(void);

// Loads the camera file: TV cameras ("cam"), region spheres ("region_sphere") and named cameras.
// Without it, falls back to the old camera2.val (TV cameras only).
void LoadCameraFile(const char* path) {
    gCamRegionSphereCount = 0;
    gTvCameraCount = 0;
    ClearNamedCams();
    if (ResourceExists(path)) {
        ValueTable* t = LoadValueTable(path);
        ValueNode* n;
        for (int i = 0; (n = t->GetChild(i)) != 0; i++) {
            if (!strcasecmp(n->GetName(), "cam")) {
                if (gTvCameras[gTvCameraCount].Load(n)) {
                    gTvCameraCount++;
                }
            } else if (!strcasecmp(n->GetName(), "region_sphere")) {
                if (gCamRegionSpheres[gCamRegionSphereCount].Load(n)) {
                    gCamRegionSphereCount++;
                }
            } else if (!ReadNamedCameraBlock(n)) {
                DebugPrint("unrecognized table '%s' in camera file", n->GetName());
            }
        }
        FreeValueTable(t);
    } else if (ResourceExists("camera2.val")) {
        ValueTable* t = LoadValueTable("camera2.val");
        ValueNode* n;
        for (int i = 0; (n = t->GetChild(i)) != 0; i++) {
            if (!strcasecmp(n->GetName(), "cam")) {
                if (gTvCameraCount < 200) {
                    if (gTvCameras[gTvCameraCount].Load(n)) {
                        gTvCameraCount++;
                    } else {
                        DebugPrint("physcam: failed to load tv camera (index %d)", i);
                    }
                } else {
                    static bool warnedTooMany;
                    if (!warnedTooMany) {
                        warnedTooMany = true;
                        DebugPrint("%s", "physcam: too many TV cameras!");
                    }
                }
            }
        }
        FreeValueTable(t);
    }
    InitDefaultNamedCams();
}

void LoadCamera3Val(void) { LoadCameraFile("camera3.val"); }

void ReloadCameraStats(void) {
    u32 keep;
    LineFollower* f = GetUtilCenterline();
    keep = f->il.mode;
    TileCamRegionLongitudes(f, GetCurrentEventType());
    f->il.mode = keep;
}


RVec3 GetTvCameraAngles(TvCamera* tv) { return RVec3(DegToRad(tv->ex.x), DegToRad(tv->ex.y), DegToRad(tv->ex.z)); }

f32 GetTvCameraFov(TvCamera* tv) {
    f32 x = MIN(gTvCameraMaxFov, DegToRad(tv->fov));
    return MAX(x, gTvCameraMinFov);
}

}  // extern "C"

#include "game/words12.h"
#include "game/ease.h"
// CamFrame: common.h's PlainValMatrix.
extern "C" {
void UpdateChaseCameraUsingPreviousMode(int to, CamRec* cam);
void TransformPointByMtx(u8* out, const f32* v, const u8* frame);
extern u8 gTvCamInCar;
extern f32 gFreeCamPose[12];    // last camera frame
int SnapToGroundWithHint(s16* h, f32* pos);
void UpdateCamShake(u8* shake, u32 t, int a);
void ApplyCamShake(u8* shake, f32* a, f32* b, f32* c);
void UpdateFunkyFov(u8* funky, u32 t, int a, int fresh, f32 fov);
void CalculateEasedPosition(u8* funky, f32* a, f32* b, f32* c, f32* d);
void UpdateCameraRumble(u8* rumble, int a, f32* frame, u8* tv, CarBody* car);
void UpdateTracksideCamera(CamRec* p, const f32* w, const f32* eye, f32 fov);
void UpdateCameraOrientation(CamRec* p, f32 fov, f32 dist, f32 zoom, f32 stiff);
void AdjustCameraForGround(CamRec* p, f32* move);
void UpdateTvZoomCamera(CamRec* p);
void UpdateTvCloseupCamera(CamRec* p);
void UpdateCameraPose(CamRec* p, const f32* rotation, f32 t);
void AdjustCameraPosition(CamRec* p, f32 k, f32 dist);
void SetupFixedCameraPose(CamRec* p);
void SetupWheelCameraPose(CamRec* p);
void SetupReverseWheelCameraPose(CamRec* p);
void SetupButtCameraPose(CamRec* p);
void OrbitCameraAroundCar(CamRec* p, f32 radius, f32 height, f32 speed);
void CalculateCameraPoseFromCarFrame(CamRec* p);

// The track's pit/route mode (3 = none).
static inline int PitMode(LineFollower* track) {
    IdealPoint* r = track->il.seg;
    return r ? r->type : 3;
}

// Per-frame TV (replay) camera: picks the best region's camera on a region change, eases moving cameras
// along the car's progress through the region, applies shake/funky fov/rumble/focus, then runs the
// camera's type. Without TV cameras it uses a grid-snapped default; with no region, an overhead view.

static inline void UpdateFixedTvCamera(CamRec* camera, f32 fov, TvCamera* tv) {
    RVec3 w = GetTvCameraAngles(tv);
    UpdateCameraPose(camera, &w.x, fov);
}

// Helper name unproven: out = a + e * (b - a) per component. Retail keeps the blended position and aim each in a stack
// vector of this helper (written, never read back) before storing them in the camera.
static inline void TvLerp3(ValVec3* out, const ValVec3& a, const ValVec3& b, f32 e) {
    RVec3 v(Lerp(a.x, b.x, e), Lerp(a.y, b.y, e), Lerp(a.z, b.z, e));
    out->x = v.x;
    out->y = v.y;
    out->z = v.z;
}

// Inline boundary supported by MWCC stack allocation: exact 12-word slot replay, unique six-record insertion, three predeclared controls and five natural misses.
// Original helper structure and name unconfirmed.
static inline void UpdateAimedTvCamera(CamRec* camera, f32 fov, TvCamera* tv) {
    RVec3 w = GetTvCameraAngles(tv);
    UpdateTracksideCamera(camera, &w.x, &tv->pos.x, fov);
}

void UpdateTvCamera(int mode, CamRec* r) {
    IdealFollower* track = ((DeityCar*)r->car->src)->Ideal();
    int group;
    switch (PitMode(track)) {
    case 1:
        group = 0;
        break;
    case 2:
        group = 1;
        break;
    default:
        static bool warnedPit;
        if (!warnedPit) {
            warnedPit = true;
            DebugPrint("%s", "PhysCam warning: car pit mode is invalid");
        }
    case 0:
        group = gCamCycles[0].cur + 2;
        break;
    }
    GetCurrentEventType();
    if (gTvCameraCount > 1) {
        int fresh = 0;
        int idx;
        if (mode == 11) {
            idx = find_best_region(r->car, group);
            if (idx >= 0) {
                r->region_index = idx;
                if (idx != r->last_region_index) {
                    r->last_region_index = idx;
                    RegionSphere* rs = &gCamRegionSpheres[idx];
                    fresh = 1;
                    r->tvCameraIndex = rs->cameras[RandomIntInRange(6, 0, rs->cameraCount)];
                }
            }
        } else {
            idx = -1;
        }
        if (idx >= 0) {
            TvCamera* tv = &gTvCameras[r->tvCameraIndex];
            if (tv->moves) {
                CamRegion* r = &gCamRegions[idx];
                if (gCamRegionsUseLongitude) {
                    f32 f = 0.0f;
                    f32 h = gCamRegionLongitude;
                    f32 lo = r->longitudes[0];
                    f32 hi = r->longitudes[1];
                    if (lo >= hi) {
                        if (h >= lo) {
                            hi += track->line->len[PitMode(track)];
                        } else {
                            lo -= track->line->len[PitMode(track)];
                        }
                    }
                    if (lo <= h && h <= hi) {
                        f = (h - lo) / (hi - lo);
                    } else {
                        lo = r->longitudes[2];
                        hi = r->longitudes[3];
                        if (lo >= hi) {
                            if (h >= lo) {
                                hi += track->line->len[PitMode(track)];
                            } else {
                                lo -= track->line->len[PitMode(track)];
                            }
                        }
                        if (lo <= h && h <= hi) {
                            f = (h - lo) / (hi - lo);
                        }
                    }
                    f32 e = Ease(f);
                    TvLerp3(&tv->pos, tv->from, tv->to, e);
                    TvLerp3(&tv->ex, tv->exFrom, tv->exTo, e);
                    tv->fov = Lerp(tv->fovFrom, tv->fovTo, e);
                } else {
                    tv->pos.x = tv->from.x;
                    tv->pos.y = tv->from.y;
                    tv->pos.z = tv->from.z;
                    tv->ex.x = tv->exFrom.x;
                    tv->ex.y = tv->exFrom.y;
                    tv->ex.z = tv->exFrom.z;
                    tv->fov = tv->fovFrom;
                }
            }
            r->pose.origin.x = tv->pos.x;
            r->pose.origin.y = tv->pos.y;
            r->pose.origin.z = tv->pos.z;
            r->vel.x = 0.0f;
            r->vel.y = 0.0f;
            r->vel.z = 0.0f;
            if (gLastTvCameraType != tv->type) {
                ResetGroundHint(&r->camGroundHint);
            }
            if (tv->flags & kTvCamShakey) {
                UpdateCamShake((u8*)&r->shakeState, GetMilliseconds(), IsPhysicsPaused());
                ApplyCamShake((u8*)&r->shakeState, (f32*)&r->look_at, (f32*)&r->carFrame.origin, (f32*)&r->carVel);
            } else {
                r->look_at.x = r->carFrame.origin.x;
                r->look_at.y = r->carFrame.origin.y;
                r->look_at.z = r->carFrame.origin.z;
            }
            if (tv->flags & kTvCamFunkyFov) {
                UpdateFunkyFov((u8*)&r->funkyFov, GetMilliseconds(), IsPhysicsPaused(), fresh, r->fov);
                r->fov = r->lastFov = Lerp(r->funkyFov.x, r->fov, r->funkyFov.y);
            }
            switch (tv->type) {
            case kTvCamPan:
                UpdateCameraOrientation(r, DegToRad(tv->fov), -1.0f, -1.0f, 0.0f);
                break;
            case kTvCamInCar: {
                f32 move[3];
                gTvCamInCar = 1;
                move[0] = 0.4f;
                move[1] = 1.0f;
                move[2] = 0.0f;
                AdjustCameraForGround(r, move);
                break;
            }
            case kTvCamChase:
                UpdateChaseCameraUsingPreviousMode(4, r);
                break;
            case kTvCamZoom:
                UpdateTvZoomCamera(r);
                break;
            case kTvCamCloseup:
                UpdateTvCloseupCamera(r);
                break;
            case kTvCamRFixed: {
                UpdateAimedTvCamera(r, GetTvCameraFov(tv), tv);
                break;
            }
            case kTvCamFixed: {
                UpdateFixedTvCamera(r, GetTvCameraFov(tv), tv);
                break;
            }
            case kTvCamFlycam:
                AdjustCameraPosition(r, tv->ex.x, tv->ex.y);
                break;
            case kTvCamHood:
                SetupFixedCameraPose(r);
                break;
            case kTvCamWheel:
                SetupWheelCameraPose(r);
                break;
            case kTvCamRevWheel:
                SetupReverseWheelCameraPose(r);
                break;
            case kTvCamButt:
                SetupButtCameraPose(r);
                break;
            case kTvCamTwirl:
                OrbitCameraAroundCar(r, 6.0f, 1.9f, 1.0f);
                break;
            case kTvCamHeli:
                CalculateCameraPoseFromCarFrame(r);
                break;
            default:
                GamePanic("Unknown camera %d", tv->type);
                break;
            }
            gLastTvCameraType = tv->type;
            if (tv->flags & kTvCamFunkyFov) {
                CalculateEasedPosition((u8*)&r->funkyFov, (f32*)&r->pose.origin, (f32*)&r->pose.origin, (f32*)&r->pose.basis.z.x, (f32*)&r->look_at);
            }
            if (tv->flags & kTvCamRumble) {
                UpdateCameraRumble((u8*)&r->link, IsPhysicsPaused(), (f32*)&r->pose, (u8*)tv, r->car);
            }
            if (tv->flags & kTvCamFocusBlur) {
                f32 d[3];
                d[0] = r->carFrame.origin.x - r->pose.origin.x;
                d[1] = r->carFrame.origin.y - r->pose.origin.y;
                d[2] = r->carFrame.origin.z - r->pose.origin.z;
                f32 focus = PSVECDotProduct((const Vec*)d, &r->pose.basis.z);
                focus = gCamFocusDistance < 0.0f ? focus : gCamFocusDistance;
                r->focus_distance = focus > 5.0f ? focus : 5.0f;
            }
        } else if (idx != -10) {
            CamPose top;  // looking straight down from 1000 above the car (one 0x30 object in retail)
            top.origin.x = 0.0f;
            top.origin.y = 1000.0f;
            top.origin.z = 0.0f;
            SetOverheadBasis(top.basis);
            TransformPointByMtx((u8*)&r->pose.origin, (f32*)&top.origin, (u8*)&r->carFrame);
            Mat3Mul(&r->pose.basis, &top.basis, &r->carFrame.basis);
            *(CamPose*)gFreeCamPose = r->pose;
        }
    } else {
        r->pose.origin.x = 100.041f * ((f32)(int)(0.5f + (50.0f + r->carFrame.origin.x / 100.041f)) - 50.0f);
        r->pose.origin.z = 100.041f * ((f32)(int)(0.5f + (50.0f + r->carFrame.origin.z / 100.041f)) - 50.0f);
        ResetGroundHint(&r->camGroundHint);
        if (!SnapToGroundWithHint(&r->camGroundHint, (f32*)&r->pose.origin)) {
            r->pose.origin.y = GetGroundHeightWithHint(&r->camGroundHint, r->carFrame.origin.x, r->carFrame.origin.z);
        }
        r->pose.origin.y += 1.5f;
        UpdateTvZoomCamera(r);
        *(CamPose*)gFreeCamPose = r->pose;
    }
}

// Defined here, below the functions that own the warned* flags: retail's .sbss has those four static locals between
// gCameraCycleRequested and these three.
extern const f32 kRegionEpsilonSq = Sq(0.01f);
u8 gCamRegionsUseLongitude;
f32 gCamRegionLongitude;

int GetCameraTypeIndex(const char* name) {
    for (int i = 0; i < 18; i++) {
        if (i != kTvCamMax && !strcasecmp(name, gCameraTypeNames[i])) {
            return i;
        }
    }
    return kTvCamMax;
}

}  // extern "C"
u32 FindEventType(const char* name);

#define REGION_MISSING "can't load region sphere - value '%s' is missing!"

int RegionSphere::Load(ValueNode* node) {
    int j;
    int i;
    Reset();
    if (!node->Has("location_x")) {
        CamRegionPrint(REGION_MISSING, "location_x");
        return 0;
    }
    pos[0] = node->GetFloat("location_x");
    if (!node->Has("location_y")) {
        CamRegionPrint(REGION_MISSING, "location_y");
        return 0;
    }
    pos[1] = node->GetFloat("location_y");
    if (!node->Has("location_z")) {
        CamRegionPrint(REGION_MISSING, "location_z");
        return 0;
    }
    pos[2] = node->GetFloat("location_z");
    if (!node->Has("radius")) {
        CamRegionPrint(REGION_MISSING, "radius");
        return 0;
    }
    radius = node->GetFloat("radius");
    group = node->GetInt("group", 2);
    const char* key;
    const char* value;
    for (i = 0; node->GetPair(i, &key, &value); i++) {
        if (!strncmp(key, "event", 5) && key[5] != '_') {
            int type = (u8)FindEventType(value);
            if (type < 32) {
                events[0] |= 1 << type;
            } else {
                events[1] |= 1 << (type - 32);
            }
        }
    }
    if (!node->Has("camera_count")) {
        CamRegionPrint(REGION_MISSING, "camera_count");
        return 0;
    }
    cameraCount = node->GetIntValue("camera_count");
    for (j = 0; j < cameraCount; j++) {
        char name[16];
        sprintf(name, "camera%d", j);
        if (!node->Has(name)) {
            CamRegionPrint(REGION_MISSING, name);
            return 0;
        }
        cameras[j] = node->GetIntValue(name);
    }
    return 1;
}
// The region writer behind the region file (dead in the shipped build; only its strings remain).
/* Helper names unproven */
void WriteText(void* f, const char* fmt, ...);
const char* EventTypeName(int type);

static void SaveRegionSphere(void* file, const RegionSphere* region) {
    WriteText(file, "table region_sphere\r\n");
    WriteText(file, "\tlocation_x\t%.3f\r\n", region->pos[0]);
    WriteText(file, "\tlocation_y\t%.3f\r\n", region->pos[1]);
    WriteText(file, "\tlocation_z\t%.3f\r\n", region->pos[2]);
    WriteText(file, "\tradius\t%.3f\r\n", region->radius);
    WriteText(file, "\tgroup\t%d\r\n", region->group);
    int n = 0;
    for (int i = 0; i < 64; i++) {
        if (region->events[i >> 5] & (1 << (i & 31))) {
            WriteText(file, "\tevent%d\t%s\r\n", n++, EventTypeName(i));
        }
    }
    WriteText(file, "\tevent_type_sanity\t%08x%08x\r\n", region->events[0], region->events[1]);
    WriteText(file, "\tcamera_count\t%d\r\n", region->cameraCount);
    for (int j = 0; j < region->cameraCount; j++) {
        WriteText(file, "\tcamera%d\t%d\r\n", j, region->cameras[j]);
    }
}

void RegionSphere::Reset(void) {
    pos[0] = 0.0f;
    pos[1] = 0.0f;
    pos[2] = 0.0f;
    radius = 10.0f;
    memset(events, 0, sizeof(events));
    cameraCount = 0;
    group = 2;
}
extern "C" {

void GetLinePointAt(LineFollower* src, f32* out, f32 at) {
    const ILPos& pos = convert_meters_to_ilpos(src, at);
    f32 t = pos.t;
    IdealPoint* q = pos.seg;
    f32 x = q->pos.x;
    out[0] = x + t * (q->next->pos.x - x);
    f32 y = q->pos.y;
    out[1] = y + t * (q->next->pos.y - y);
}


// Finds where the looping path `track` crosses the circle of squared radius `r2` around `c`, between
// path positions a and b (b may have wrapped past the loop end), by bisection.

f32 FindTrackCircleIntersection(LineFollower* track, const f32* center, f32 a, f32 b, f32 radius_squared) {
    V2 qa;
    V2 qb;
    V2 da;
    V2 db;
    f32 wrap = track->line->len[0];
    if (a > b) {
        f32 span = b - (a - wrap);
        if (span * span < kRegionEpsilonSq) {
            return a;
        }
    } else {
        f32 span = b - a;
        if (span * span < kRegionEpsilonSq) {
            return a;
        }
    }
    const ILPos& pa = convert_meters_to_ilpos(track, a);
    qa.x = ILerpT(pa.t, pa.seg->pos.x, pa.seg->next->pos.x);
    qa.y = ILerpT(pa.t, pa.seg->pos.y, pa.seg->next->pos.y);
    da.y = qa.y - center[1];
    da.x = qa.x - center[0];
    f32 ea = (f32)AbsD(radius_squared - (da.x * da.x + da.y * da.y));
    if (ea < kRegionEpsilonSq) {
        return a;
    }
    const ILPos& pb = convert_meters_to_ilpos(track, b);
    qb.x = ILerpT(pb.t, pb.seg->pos.x, pb.seg->next->pos.x);
    qb.y = ILerpT(pb.t, pb.seg->pos.y, pb.seg->next->pos.y);
    db.y = qb.y - center[1];
    db.x = qb.x - center[0];
    f32 eb = (f32)AbsD(radius_squared - (db.x * db.x + db.y * db.y));
    if (eb < kRegionEpsilonSq) {
        return b;
    }
    f32 mid;
    if (a > b) {
        mid = (b + (a - wrap)) / 2.0f;
        if (mid < 0.0f) {
            mid += wrap;
        }
    } else {
        mid = (a + b) / 2.0f;
    }
    if (ea < eb) {
        return FindTrackCircleIntersection(track, center, a, mid, radius_squared);
    }
    return FindTrackCircleIntersection(track, center, mid, b, radius_squared);
}

void LogCamLongitude(const char* name, LineFollower* src, f32 x) {
    f32 v[2];
    GetLinePointAt(src, v, x);
    CamRegionPrint("  %s: %.3f  (%.3f, %.3f)", name, x, v[0], v[1]);
}

int IsStrictlyBetween(f32 x, f32 a, f32 b) {
    if (a < b) {
        return a < x && x < b;
    }
    return a > x && x > b;
}

int IsBetweenInclusive(f32 x, f32 a, f32 b) {
    return x == a || x == b || IsStrictlyBetween(x, a, b);
}

}  // extern "C"
// V2, ILPos and LineFollower: game/idealline.h.

extern "C" {
int IsBetweenInclusive(f32 x, f32 a, f32 b);
void GetLinePointAt(LineFollower* src, f32* out, f32 at);
void LogCamLongitude(const char* name, LineFollower* src, f32 x);
extern f32 __float_epsilon[];  // epsilon
}

// Works out this region's heading windows on `line`: where the sphere's circle crosses the line
// (two crossings = one window, four = two), falling back to the nearest line point +- radius.
// Actual ring-head query: reads the required line and points fields.
// Name/original source API unproven; no identity-only pointer wrapper.
static inline IdealPoint* RegionRingHead(LineFollower* follower) {
    return follower->line->points;
}

void CamRegion::Prepare(LineFollower* line) {
    V2C center(cam->pos[0], cam->pos[2]);
    V2 s;
    V2 e;
    V2 dir;
    V2 rel;
    f32 sol[2];
    V2 pt;
    V2 d1;
    V2 d2;
    f32 wrap;
    f32 rad = cam->radius;
    wrap = line->line->len[0];
    f32 r2 = rad * rad;
    line->il.mode = camera_group_to_line_mode(cam->group);
    IdealPoint* first = RegionRingHead(line);
    IdealPoint* seg;
    int k = 0;
    int done = 0;
    seg = first;
    do {
        int n = 0;
        double d;
        f32 m;
        s.x = ILerpT(0.0f, seg->pos.x, seg->next->pos.x);
        s.y = ILerpT(0.0f, seg->pos.y, seg->next->pos.y);
        e.x = ILerpT(1.0f, seg->pos.x, seg->next->pos.x);
        e.y = ILerpT(1.0f, seg->pos.y, seg->next->pos.y);
        dir.x = e.x - s.x;
        dir.y = e.y - s.y;
        f32 a = Sq(dir.x) + Sq(dir.y);
        rel.x = s.x - center.x;
        rel.y = s.y - center.y;
        f32 b = 2.0f * (rel.x * dir.x + rel.y * dir.y);
        f32 c = Sq(rel.x) + Sq(rel.y) - r2;
        f32 disc = b * b - 4.0f * a * c;
        d = __fabs(a);
        m = (f32)d;
        if (!(m <= __float_epsilon[0]) && disc > 0.0f) {
            f32 q = (f32)sqrt(disc);
            n = 2;
            f32 denominator = 2.0f * a;
            sol[0] = (-b - q) / denominator;
            sol[1] = (-b + q) / denominator;
        }
        for (int j = 0; j < n; j++) {
            if (IsBetweenInclusive(sol[j], 0.0f, 1.0f)) {
                f32 v = seg->dist + seg->len * sol[j];
                if (k < 4) {
                    longitudes[k++] = v;
                    CamRegionPrint("  solution: %.3f", longitudes[k - 1]);
                } else {
                    CamRegionPrint("    too many solutions, discarding %.3f", v);
                }
            }
        }
        IdealPoint* next = seg->next;
        u32 idx = seg->ilpos;
        seg = next;
        if (next == first || k >= 4 || next->ilpos == 0) {
            done = 1;
        } else if (next->ilpos < idx) {
            CamRegionPrint("** PhysCam: lon_idx < old_lon_idx, but lon_idx != 0");
            done = 1;
        }
    } while (!done);
    if (k == 0) {
        CamRegionPrint("failed to find intersection, using lame method");
        ILPos pos;
        line->Locate(&center, 0, &pos, 0);
        f32 mid = pos.seg->dist + pos.seg->len * pos.t;
        f32 lo = mid - rad;
        if (rad > mid) {
            lo += wrap;
        }
        f32 hi = mid + rad;
        if (rad > wrap - mid) {
            hi -= wrap;
        }
        longitudes[0] = FindTrackCircleIntersection(line, &center.x, lo, mid, r2);
        longitudes[1] = FindTrackCircleIntersection(line, &center.x, mid, hi, r2);
        k = 2;
    } else if (k == 1) {
        longitudes[1] = longitudes[0];
        k++;
    } else if (k == 3) {
        longitudes[3] = longitudes[2];
        k++;
    }
    if (k > 2) {
        CamRegionPrint("  region is in the x!");
        dual = 1;
    } else {
        dual = 0;
    }
    GetLinePointAt(line, &pt.x, 0.5f * (longitudes[0] + longitudes[1]));
    d1.y = pt.y - center.y;
    d1.x = pt.x - center.x;
    if (d1.x * d1.x + d1.y * d1.y > r2) {
        if (dual) {
            GetLinePointAt(line, &pt.x, 0.5f * (longitudes[1] + longitudes[2]));
            d2.y = pt.y - center.y;
            d2.x = pt.x - center.x;
            if (d2.x * d2.x + d2.y * d2.y > r2) {
                dual = 0;
            } else {
                f32 first0 = longitudes[0];
                memmove(&longitudes[0], &longitudes[1], 12);
                longitudes[3] = first0;
            }
        }
        if (!dual) {
            f32 t0 = longitudes[0];
            longitudes[0] = longitudes[1];
            longitudes[1] = t0;
        }
    }
    CamRegionPrint("  finding line points for (%.3f, %.3f)", center.x, center.y);
    LogCamLongitude("start_long", line, longitudes[0]);
    LogCamLongitude("end_long", line, longitudes[1]);
    if (dual) {
        LogCamLongitude("start_long_2", line, longitudes[2]);
        LogCamLongitude("end_long_2", line, longitudes[3]);
    }
}
extern "C" {

int IsInWrappedRange(f32 x, f32 a, f32 b, f32 m) {
    if (a == b) {
        return 1;
    }
    if (a > b) {
        if (a > x) {
            a -= m;
        } else {
            b += m;
        }
    }
    return x >= a && x <= b;
}


// How strongly `r` applies to `car` (0..1 into *weight); returns whether the region is usable.
}  // extern "C"
int CamRegion::Weight(CarBody* car, f32* weight, int type) {
    *weight = 0.0f;
    if (!cam->cameraCount) {
        return 0;
    }
    if (type != -1 && type != cam->group) {
        return 0;
    }
    int ok = 1;
    if (gCamRegionsUseLongitude) {
        f32 wrap = ((DeityCar*)car->src)->Ideal()->line->len[0];
        if (IsInWrappedRange(gCamRegionLongitude, longitudes[0], longitudes[1], wrap) ||
            (dual && IsInWrappedRange(gCamRegionLongitude, longitudes[2], longitudes[3], wrap))) {
            *weight = 1.0f;
            return 1;
        }
        ok = 0;
    }
    f32 d = PSVECDistance(&car->mtx.pos, (const Vec*)cam) - cam->radius;
    if (d <= 0.0f) {
        *weight = 1.0f;
    } else {
        *weight = 1.0f / (1.0f + d);
    }
    return ok;
}

// One "cam" table: position, extras, field of view ("new_fov", or old-style "fov" * 0.75), type and
// flags, plus an optional end pose ("x_a"...) the camera moves to.
/* Helper name unproven */
static inline int CameraEffectValueOf(const int& value) { return value; }
/* Helper name unproven: the complete byte-effect mask calculation. */
static inline int ComposeCameraEffects(int first, int shakey, int rumble, int blur) {
    // The bits stay literals (kTvCamShakey, kTvCamRumble, kTvCamFocusBlur): an enum constant in these
    // ternaries changes TvCamera::Load's code.
    int s = shakey ? 2 : 0;
    int r = rumble ? 4 : 0;
    int b = blur ? 8 : 0;
    return first | s | r | b;
}
int TvCamera::Load(ValueNode* node) {
    if (node->Has("x") && node->Has("y") && node->Has("z") && (node->Has("fov") || node->Has("new_fov")) && node->Has("type")) {
        pos.x = node->GetFloat("x");
        pos.y = node->GetFloat("y");
        pos.z = node->GetFloat("z");
        if (node->Has("new_fov")) {
            fov = node->GetFloat("new_fov");
        } else {
            fov = 0.75f * node->GetFloat("fov");
        }
        type = GetCameraTypeIndex(node->GetValue("type"));
        ex.x = node->GetFloat("ex_1", 0.0f);
        ex.y = node->GetFloat("ex_2", 0.0f);
        ex.z = node->GetFloat("ex_3", 1.0f);
        int funky = node->GetBool("funky_fov", 0);
        int shakey = node->GetBool("shakey", 0);
        int rumble = node->GetBool("rumble", 0);
        int blur = node->GetBool("focus_blur", 0);
        flags = ComposeCameraEffects(CameraEffectValueOf(funky), shakey, rumble, blur);
        switch (type) {
        case kTvCamSPan:
            type = kTvCamPan;
            flags |= kTvCamShakey;
            break;
        case kTvCamSZoom:
            flags |= kTvCamShakey;
            type = kTvCamZoom;
            break;
        case kTvCamSCloseup:
            type = kTvCamCloseup;
            flags |= kTvCamShakey;
            break;
        case kTvCamRFixed:
            type = kTvCamFixed;
            flags |= kTvCamRumble;
            break;
        }
        if (node->Has("x_a") && node->Has("y_a") && node->Has("z_a")) {
            moves = 1;
            from = pos;
            exFrom = ex;
            fovFrom = fov;
            to.x = node->GetFloat("x_a", pos.x);
            to.y = node->GetFloat("y_a", 20.0f + pos.y);
            to.z = node->GetFloat("z_a", pos.z);
            if (node->Has("new_fov_a")) {
                fovTo = node->GetFloat("new_fov_a");
            } else if (node->Has("fov_a")) {
                fovTo = 0.75f * node->GetFloat("fov_a");
            } else {
                fovTo = fovFrom;
            }
            exTo.x = node->GetFloat("ex_1_a", exFrom.x);
            exTo.y = node->GetFloat("ex_2_a", exFrom.y);
            exTo.z = node->GetFloat("ex_3_a", exFrom.z);
        } else {
            moves = 0;
        }
        return 1;
    }
    return 0;
}

// The camera writer behind the camera file (dead in the shipped build; only its strings remain).
/* Helper names unproven */
const char* CamTypeName(int type);
const char* BoolName(int v);

static void SaveTvCamera(void* file, const TvCamera* camera) {
    WriteText(file, "table cam\r\n");
    WriteText(file, "\ttype\t\t%s\r\n", CamTypeName(camera->type));
    WriteText(file, "\tfunky_fov\t\t%s\r\n", BoolName(camera->flags & kTvCamFunkyFov));
    WriteText(file, "\tshakey\t\t%s\r\n", BoolName(camera->flags & kTvCamShakey));
    WriteText(file, "\trumble\t\t%s\r\n", BoolName(camera->flags & kTvCamRumble));
    WriteText(file, "\tfocus_blur\t\t%s\r\n", BoolName(camera->flags & kTvCamFocusBlur));
    WriteText(file, "\tx\t\t%1.1f\r\n", camera->pos.x);
    WriteText(file, "\ty\t\t%1.1f\r\n", camera->pos.y);
    WriteText(file, "\tz\t\t%1.1f\r\n", camera->pos.z);
    WriteText(file, "\tex_1\t\t%1.1f\r\n", camera->ex.x);
    WriteText(file, "\tex_2\t\t%1.1f\r\n", camera->ex.y);
    WriteText(file, "\tex_3\t\t%1.1f\r\n", camera->ex.z);
    WriteText(file, "\tnew_fov\t\t%1.1f\r\n", camera->fov);
    if (camera->moves) {
        WriteText(file, "\tx_a\t\t%1.1f\r\n", camera->to.x);
        WriteText(file, "\ty_a\t\t%1.1f\r\n", camera->to.y);
        WriteText(file, "\tz_a\t\t%1.1f\r\n", camera->to.z);
        WriteText(file, "\tex_1_a\t\t%1.1f\r\n", camera->exTo.x);
        WriteText(file, "\tex_2_a\t\t%1.1f\r\n", camera->exTo.y);
        WriteText(file, "\tex_3_a\t\t%1.1f\r\n", camera->exTo.z);
        WriteText(file, "\tnew_fov_a\t\t%1.1f\r\n", camera->fovTo);
    }
    WriteText(file, "NICE_CAMERA_NAME");
}
extern "C" {

void InitCamCycles(void) {
    memset(gCamCycles, 0, sizeof(gCamCycles));
    gCamCycles[1].first = 0;
    gCamCycles[1].count = 1;
    gCamCycles[2].first = 1;
    gCamCycles[2].count = 1;
    gCamCycles[3].first = 2;
    gCamCycles[3].count = 3;
    gCamCycles[4].first = 5;
    gCamCycles[4].count = 3;
    LoadCamera3Val();
}

void ResetTvCamera(void) {
    ReloadCameraStats();
    gLastTvCameraType = 0x12;
}

void fn_802733F0(void) {}

void AdvanceCameraCycle(CamRec* camera) {
    if (!camera->reset && gCameraCycleRequested) {
        int t = CameraModeToCycleIndex(camera->mode);
        if (t != 6) {
            CamCycle* c = &gCamCycles[t];
            if (++c->cur >= c->count) {
                c->cur = 0;
            }
            if (c->count > 1) {
                camera->reset = 1;
            }
        }
    }
    gCameraCycleRequested = 0;
}

void UpdateTvCameraMode(int mode, CamRec* camera) { UpdateTvCamera(mode, camera); }

int CameraModeToCycleIndex(int x) {
    switch (x) {
    case 0xB:
        return 0;
    case 0xC:
        return 1;
    case 0xD:
        return 2;
    case 0xE:
        return 3;
    case 0xF:
        return 4;
    default:
        return 6;
    }
}

extern u8 gTvCamInCar;

// HUD/feature flags for the camera used in `mode`.
u32 GetCameraModeFlags(int mode) {
    int t = CameraModeToCycleIndex(mode);
    u32 f = 0;
    if (gTvCamInCar) {
        f |= 8;
    } else if (t != 6 && t != 0) {
        CamCycle* c = &gCamCycles[t];
        CamView* v = &gCamCycleViews[c->cur + c->first];
        if (!v->b24) {
            f |= 1;
        } else if (v->type == 2) {
            f |= 2;
        } else if (v->type == 0) {
            f |= 8;
        }
        if (!v->b25) {
            f |= 4;
        }
    } else if (mode != 1) {
        switch (mode) {
        case 2:
            f |= 6;
            break;
        case 0:
            f |= 8;
            break;
        default:
            f |= 5;
            break;
        }
    }
    return f;
}

void SetPrimaryCameraCycleRequest(int view, u8 requested) {
    if (view == 0) {
        gCameraCycleRequested = requested;
    }
}

void TransformPointByMtx(u8* out, const f32* v, const u8* frame);
void CalculateCameraPoseFromCar(CamRec* p);
void UpdateCameraFrame(CamRec* p);
void UpdateChaseCameraForMode(int to, int from, CamRec* cam);
void UpdateChaseCameraUsingPreviousMode(int to, CamRec* cam);


// Applies the current view of camera cycle `ci` to camera `p`.
void camera_car(CamRec* camera, int ci) {
    CamCycle* cyc = &gCamCycles[ci];
    CamView* v = &gCamCycleViews[cyc->first + cyc->cur];
    switch (v->type) {
    case 34: {
        camera->pose = camera->carFrame;
        PlainValMatrix f;
        f.origin.x = v->off[0];
        f.origin.y = v->off[1];
        f.origin.z = v->off[2];
        SetRotVec(&f.basis, RVec3(DegToRad(v->rot[0]), DegToRad(v->rot[1]), DegToRad(v->rot[2])));
        TransformPointByMtx((u8*)&camera->pose.origin, (f32*)&f.origin, (u8*)&camera->carFrame);
        Mat3Mul(&camera->pose.basis, &f.basis, &camera->carFrame.basis);
        camera->fov = DegToRad(v->fov);
        break;
    }
    case 0:
        CalculateCameraPoseFromCar(camera);
        break;
    case 2:
        UpdateCameraFrame(camera);
        break;
    case 4:
    case 5:
    case 7: {
        int t = CameraModeToCycleIndex(camera->prevMode);
        if (!(t == 6 || t == 0 || t == ci)) {
            CamCycle* o = &gCamCycles[t];
            UpdateChaseCameraForMode(v->type, gCamCycleViews[o->first + o->cur].type, camera);
        } else {
            UpdateChaseCameraForMode(v->type, gCamCycleViews[cyc->first + (cyc->count + cyc->cur - 1) % cyc->count].type, camera);
        }
        break;
    }
    default:
        DebugPrint("camera_car: unexpected camera type %d", v->type);
        UpdateChaseCameraUsingPreviousMode(4, camera);
        break;
    }
}

}  // extern "C"
// Saving the edited camera set (dead in the shipped build; only its strings remain).
/* Helper names unproven */
void SaveCameraFiles(const char* qrs, const char* val, const char* txt);

static void SaveCameras(void) {
    SaveCameraFiles("qcamera3.qrs", "qcamera3.val", "camera3.txt");
}

CamRegion::~CamRegion(void) {}
