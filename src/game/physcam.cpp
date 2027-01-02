// Physics camera: cammgr.cpp calls it while camera poses are made on the simulation side. In the US game it does:
// 1. InitCamCycles (camera-manager start) sets up the view cycles and loads camera3.val; here only its namedcam
//    blocks are read, for namedcam.cpp.
// 2. Each frame, the replay's d-pad views left, right and up (kCamLeft, kCamRight, kCamUp, from replay.cpp) run
//    camera_car: a fixed mount on the truck from gCamCycleViews. No cycle ever advances, so each keeps its first view.
// 3. The view determines whether to draw the truck's body, suspension, shadow and dashboard.
// The only regular race view follows the truck (mode 4). During single-player racing, the camera can swing
// around a crashed player truck. A finish view can also take over. camfov.cpp handles the chase camera in
// races and the default and Down views in replay.
// Unused: the TV cameras (kCamTv, UpdateTvCamera), region spheres and their longitude windows (metres along the center
// line): no shipped camera file has a cam or region_sphere block, there is no camera2.val, and kCamTv's only askers
// are jump cameras (no event has a jump_file) and the arena pre/post-race overlays (never made). Mode 0xF: never set.
// Talks to: cammgr, world, gameloop, replay, namedcam, res, camstate, idealline and ground (last three unused here).
#include "game/camfov.h"
#include "game/namedcam.h"
#include "game/camstate.h"
#include "game/race.h"
#include "game/mem.h"
#include "game/cammgr.h"
#include "game/valmatrix_mul.h"
#include "game/matrixutil.h"
#include <stdio.h>

#include "game/common.h"
#include "game/physcam.h"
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
#include <stdlib.h>
#include "game/mathutil.h"


// A position on a camera path: the segment and how far along it.
#include "game/ilpos.h"
#include "game/vec3_inl.h"
#include "game/v2ops.h"
#include "game/floatops.h"

void TileCamRegionLongitudes(CenterLine* line, u32 id);
void LoadCameraFile(const char* path);
void UpdateTvCamera(int mode, CamRec* r);


// One selectable camera view.
struct CamCycleView {
    s32 type;       // offset 0x0, 34: a fixed mount (off, rot, fov); else a camera mode (0, 2, or chase 4, 5, 7)
    u8 pad4[0x4];
    Vec off;        // offset 0x8, mount offset in the car frame
    Vec rot;        // offset 0x14, rotation vector (degrees)
    f32 fov;        // offset 0x20 (degrees)
    u8 hidesCarBody; // offset 0x24, 0 sets camera flag 1 (ViewShowsCarBody)
    // 0 sets camera flag 4.
    u8 b25;          // offset 0x25
    u8 pad26[0x2];
};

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

// Cycles 1 to 4 (kCamLeft, kCamRight, kCamUp, 0xF) own views 0, 1, 2 to 4 and 5 to 7; cycle 0 (kCamTv) none. Only
// views 0 to 2 are ever shown: side mounts 0.7 m out, turned 90 degrees, and a mount 1.5 m ahead, all 2 m up, with
// the truck's body and shadow hidden.
// DUMP_DATA gCamCycleViews {s32,u8[4],f32[3],f32[3],f32,u8,u8,u8[2]}
CamCycleView gCamCycleViews[8] = {
#include "dumpdata/gCamCycleViews.inc"
};

f32 gCamFocusDistance = -1.0f;  // focus distance override (< 0: use the target); nothing sets it

class RegionSphere;

// One camera region record (its vptr follows the data).
class CamRegion {
public:
public:
    RegionSphere* cam;  // offset 0x0, null when unused
    f32 longitudes[4]; // offset 0x4; two consecutive real low/high windows
    u8 dual;         // offset 0x14, second window in use
    u8 pad15[0x3];

    // Clears the sphere pointer in each of 32 static regions. Shipped camera files supply no spheres.
    CamRegion(void) { cam = 0; }
    // Leaves the separately stored region spheres alone when a camera region is destroyed.
    virtual ~CamRegion(void) {}  // vptr at 0x18
    virtual int Weight(CarBody* car, f32* weight, int type);
    virtual void Prepare(CenterLine* line);
};

// The Wii layout requires a 28-byte CamRegion.
#ifdef __MWERKS__  // the Wii size: the pointers make it larger on a 64-bit PC
typedef char RegionLongitudeExtentMustRemain28[(sizeof(CamRegion) == 0x1C) ? 1 : -1];
#endif

// A "region_sphere" table from the camera file (0x60); camera regions point at these.
class RegionSphere {
public:
    // Starts a region sphere at the origin with radius 10, group 2, cleared event masks and no cameras.
    RegionSphere(void) { Reset(); }
    void Reset(void);
    int Load(ValueNode* node);
    ValVec3 pos;      // offset 0x0, location_x/y/z
    f32 radius;       // offset 0xC
    u32 events[2];    // offset 0x10, event types the region applies to (bit per type)
    s32 cameras[16];  // offset 0x18, TV camera indices
    s32 cameraCount;  // offset 0x58
    // Picks the racing line mode (camera_group_to_line_mode); "group", default 2.
    s32 group;        // offset 0x5C
};

// A TV camera: one "cam" table from the camera file (0x60).
class TvCamera {
public:
    // Empty constructor for 200 static TV camera slots. Shipped camera files have no cam entries to load.
    TvCamera(void) {}
    // Empty destructor for a slot in the static TV camera array.
    ~TvCamera(void) {}
    int Load(ValueNode* node);
    ValVec3 pos;      // offset 0x0, x/y/z
    ValVec3 ex;       // offset 0xC, ex_1..ex_3
    // Degrees: the file's "new_fov", or 0.75 times its "fov".
    f32 fov;         // offset 0x18
    u8 moves;        // offset 0x1C, has an "_a" end pose
    u8 flags;        // offset 0x1D, 1 funky_fov, 2 shakey, 4 rumble, 8 focus_blur
    u8 pad1E[2];
    // from, exFrom and fovFrom are a moving camera's start: copies of pos, ex and fov.
    ValVec3 from;     // offset 0x20
    ValVec3 to;       // offset 0x2C, x_a/y_a/z_a
    ValVec3 exFrom;   // offset 0x38
    ValVec3 exTo;     // offset 0x44, ex_1_a..ex_3_a
    f32 fovFrom;     // offset 0x50
    f32 fovTo;       // offset 0x54, new_fov_a / fov_a
    // One of the kTvCam* behaviours.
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
extern const f32 kRegionEpsilonSq;
extern u8 gCamRegionsUseLongitude;
extern f32 gCamRegionLongitude;

int CameraModeToCycleIndex(int x);


// Discards camera region diagnostic messages.
void CamRegionPrint(const char* fmt, ...) {}

// Returns the world event type for the longitude test against 0x100. The unused TV update ignores the result.
u32 GetCurrentEventType(void) { return GetWorldRaceOpts()->type; }

// Clears the cam pointer in all 32 region slots and resets the region count to zero.
void ResetCamRegions(void) {
    for (int i = 0; i < 32; i++) {
        gCamRegions[i].cam = 0;
    }
    gCamRegionCount = 0;
}


// Collects the camera regions usable for this event; falls back to region 0.
void PrepareCameraRegions(CenterLine* line, u32 flags) {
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
            gCamRegions[gCamRegionCount].cam = cam;
            if (check) {
                gCamRegions[gCamRegionCount].Prepare(line);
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

// Maps a camera group to a line mode: group 0 gives 1, group 1 gives 2, any other group 0.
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

// The layout follows the actual 8-byte stack records passed to qsort.
// A view into a camera track's angle window; `alt` selects the second window.
struct AngleRef {
    CamRegion* track;  // actual owner of the four heading-window fields
    u8 alt;     // offset 0x4
};

// qsort comparison of two AngleRefs by the start of their window (longitudes[0], or longitudes[2] when alt is set):
// returns the difference left - right truncated to an integer, so ascending by start.
int CompareAngleRefs(const void* a, const void* b) {
    const AngleRef* left = (const AngleRef*)a;
    const AngleRef* right = (const AngleRef*)b;
    f32* pb;
    f32* pa;
    if (right->alt) {
        pb = &right->track->longitudes[2];
    } else {
        pb = &right->track->longitudes[0];
    }
    if (left->alt) {
        pa = &left->track->longitudes[2];
    } else {
        pa = &left->track->longitudes[0];
    }
    return (s32)(*pa - *pb);
}

// Returns a pointer to the lower longitude endpoint at index 2 for the alternate window or 0 otherwise.
static inline f32* AngleLo(AngleRef* angle_ref) {
    return angle_ref->alt ? &angle_ref->track->longitudes[2] : &angle_ref->track->longitudes[0];
}
// Returns a pointer to the upper longitude endpoint at index 3 for the alternate window or 1 otherwise.
static inline f32* AngleHi(AngleRef* angle_ref) {
    return angle_ref->alt ? &angle_ref->track->longitudes[3] : &angle_ref->track->longitudes[1];
}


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
    v = MaxF(v, mid);
    if (v >= wrap) {
        v -= wrap;
    }
    *AngleHi(a) = v;
    *AngleLo(b) = v;
}

// Collects the usable regions for `line` (PrepareCameraRegions), then (when id bit 8 is set) makes each camera group's
// heading windows tile the full circle: sorted by start, neighbours meet halfway.
void TileCamRegionLongitudes(CenterLine* line, u32 id) {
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
                f32 wrap = line->GetLine()->Length(g);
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


// find_best_region: the index into gCamRegionSpheres of the sphere whose region suits `car` best for camera group
// `type` (-1 = any), or -1 for none; regions that do not apply still win over nothing if they have cameras.
int find_best_region(CarBody* car, int type) {
    f32 best = -1.0f;
    f32 altBest = -1.0f;
    CamRegion* r;
    int found = 0;
    int foundAlt = 0;
    int bestIdx = -1;
    int altIdx = -1;
    if (gCamRegionsUseLongitude) {
        IdealFollower* track = car->src->Ideal();
        f32* heading = &gCamRegionLongitude;
        if (IsPhysicsPacketPlayback()) {
            ILPos pos = track->DecodePackedPosition(car->ilpos);
            *heading = pos.Dist();
        } else {
            ILPos pos = track->DecodePackedPosition(track->GetAbsoluteIlpos(&track->il));
            *heading = pos.Dist();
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

  // named camera table (namedcam.cpp)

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

// Loads camera3.val for named cameras during cycle setup. The camera2.val fallback has no shipped file.
void LoadCamera3Val(void) { LoadCameraFile("camera3.val"); }

// Prepares camera regions for the current event and joins adjacent longitude windows
// when event bit 0x100 is set. Restores the previous centerline mode.
void ReloadCameraStats(void) {
    u32 keep;
    CenterLine* f = GetUtilCenterline();
    keep = f->il.mode;
    TileCamRegionLongitudes(f, GetCurrentEventType());
    f->il.mode = keep;
}


// Converts all three fixed TV camera angles from degrees to radians on a path unused by shipped camera data.
RVec3 GetTvCameraAngles(TvCamera* tv) { return RVec3(DegToRad(tv->ex.x), DegToRad(tv->ex.y), DegToRad(tv->ex.z)); }

// Unused without TV camera entries. Converts the field of view to radians and clamps it to the TV limits.
f32 GetTvCameraFov(TvCamera* tv) {
    f32 x = MinF(gTvCameraMaxFov, DegToRad(tv->fov));
    return MaxF(x, gTvCameraMinFov);
}

#include "game/ease.h"

// The track's pit/route mode (3 = none).
static inline int PitMode(CenterLine* track) {
    IdealPoint* r = track->il.seg;
    return r ? r->type : 3;
}

// Unused: would place and aim the TV view's camera for a truck. No event requests the TV view. With fewer
// than two TV cameras, the view would zoom from a grid point near the truck. With two or more, each change of
// camera region would pick a random camera there. If no region could supply a camera, the view would look
// down from above the truck's roof and tilt with the truck. Moving shots would follow the truck's progress
// through the region when the game tracks distance along the course. Shots could zoom, shake or vibrate
// as trucks pass. The focus setting would set a distance, but the game draws no blur.
void UpdateTvCamera(int mode, CamRec* r) {
    IdealFollower* track = r->car->src->Ideal();
    int group;
    // Map the car's pit mode to a camera-region group.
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
        if (mode == kCamTv) {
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
            // Interpolate moving TV cameras along track longitude, then apply camera shake and FOV easing.
            if (tv->moves) {
                CamRegion* r = &gCamRegions[idx];
                // Try two longitude ranges in order, allowing either to cross the lap boundary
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
                        f = InvLerp(lo, hi, h);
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
                            f = InvLerp(lo, hi, h);
                        }
                    }
                    f32 e = Ease(f);
                    tv->pos = RVec3(Lerp(tv->from.x, tv->to.x, e), Lerp(tv->from.y, tv->to.y, e),
                                    Lerp(tv->from.z, tv->to.z, e));
                    tv->ex = RVec3(Lerp(tv->exFrom.x, tv->exTo.x, e), Lerp(tv->exFrom.y, tv->exTo.y, e),
                                   Lerp(tv->exFrom.z, tv->exTo.z, e));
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
            r->pose.pos.x = tv->pos.x;
            r->pose.pos.y = tv->pos.y;
            r->pose.pos.z = tv->pos.z;
            r->vel.x = 0.0f;
            r->vel.y = 0.0f;
            r->vel.z = 0.0f;
            if (gLastTvCameraType != tv->type) {
                ResetGroundHint(&r->camGroundHint);
            }
            if (tv->flags & kTvCamShakey) {
                UpdateCamShake(&r->shakeState, GetMilliseconds(), IsPhysicsPaused());
                ApplyCamShake(&r->shakeState, &r->look_at, &r->carFrame.pos, &r->carVel);
            } else {
                r->look_at.x = r->carFrame.pos.x;
                r->look_at.y = r->carFrame.pos.y;
                r->look_at.z = r->carFrame.pos.z;
            }
            if (tv->flags & kTvCamFunkyFov) {
                UpdateFunkyFov(&r->funkyFov, GetMilliseconds(), IsPhysicsPaused(), fresh, r->fov);
                r->fov = r->lastFov = Lerp(r->funkyFov.target, r->fov, r->funkyFov.t);
            }
            // Compute the camera pose for the chosen TV camera type.
            switch (tv->type) {
            case kTvCamPan:
                UpdateCameraOrientation(r, DegToRad(tv->fov), -1.0f, -1.0f, 0.0f);
                break;
            case kTvCamInCar: {
                ValVec3 move;
                gTvCamInCar = 1;
                move.x = 0.4f;
                move.y = 1.0f;
                move.z = 0.0f;
                AdjustCameraForGround(r, &move);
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
            // Never reached: Load turns R_FIXED into kTvCamFixed plus kTvCamRumble.
            case kTvCamRFixed:
                UpdateRumbleFixedTvCamera(r, GetTvCameraAngles(tv), &tv->pos, GetTvCameraFov(tv));
                break;
            case kTvCamFixed:
                UpdateCameraPose(r, GetTvCameraAngles(tv), GetTvCameraFov(tv));
                break;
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
                CalculateEasedPosition(&r->funkyFov, &r->pose.pos, &r->pose.pos, &r->pose.rot.z, &r->look_at);
            }
            if (tv->flags & kTvCamRumble) {
                UpdateCameraRumble(&r->link, IsPhysicsPaused(), &r->pose, &tv->pos, r->car);
            }
            if (tv->flags & kTvCamFocusBlur) {
                ValVec3 d;
                SubtractVec3(&d, r->carFrame.pos, r->pose.pos);
                f32 focus = PSVECDotProduct(&d, &r->pose.rot.z);
                focus = gCamFocusDistance < 0.0f ? focus : gCamFocusDistance;
                r->focus_distance = MaxF(focus, 5.0f);
            }
        } else if (idx != -10) {
            ValMatrix top;  // looking straight down from 1000 above the car
            top.pos.x = 0.0f;
            top.pos.y = 1000.0f;
            top.pos.z = 0.0f;
            SetOverheadBasis(top.rot);
            MulRigidMtx(&r->pose, top, &r->carFrame);
            gFreeCamPose = r->pose;
        }
    } else {
        r->pose.pos.x = 100.041f * ((f32)(int)(0.5f + (50.0f + r->carFrame.pos.x / 100.041f)) - 50.0f);
        r->pose.pos.z = 100.041f * ((f32)(int)(0.5f + (50.0f + r->carFrame.pos.z / 100.041f)) - 50.0f);
        ResetGroundHint(&r->camGroundHint);
        if (!SnapToGroundWithHint(&r->camGroundHint, &r->pose.pos)) {
            r->pose.pos.y = GetGroundHeightWithHint(&r->camGroundHint, r->carFrame.pos.x, r->carFrame.pos.z);
        }
        r->pose.pos.y += 1.5f;
        UpdateTvZoomCamera(r);
        gFreeCamPose = r->pose;
    }
}

extern const f32 kRegionEpsilonSq = Sq(0.01f);
u8 gCamRegionsUseLongitude;
f32 gCamRegionLongitude;

// TvCamera::Load matches camera names without regard to case.
// The search skips kTvCamMax and returns it for an unknown name.
int GetCameraTypeIndex(const char* name) {
    for (int i = 0; i < 18; i++) {
        if (i != kTvCamMax && !strcasecmp(name, gCameraTypeNames[i])) {
            return i;
        }
    }
    return kTvCamMax;
}

#define REGION_MISSING "can't load region sphere - value '%s' is missing!"

// Reads a sphere for LoadCameraFile. It requires a centre, radius and camera_count,
// then reads that many camera indices. A count of zero is accepted.
int RegionSphere::Load(ValueNode* node) {
    int j;
    int i;
    // Reset, require the position and radius, read group (default 2), then set one bit in events[0..1] for each
    // "event*" key (not "event_*").
    Reset();
    if (!node->Has("location_x")) {
        CamRegionPrint(REGION_MISSING, "location_x");
        return 0;
    }
    pos.x = node->GetFloat("location_x");
    if (!node->Has("location_y")) {
        CamRegionPrint(REGION_MISSING, "location_y");
        return 0;
    }
    pos.y = node->GetFloat("location_y");
    if (!node->Has("location_z")) {
        CamRegionPrint(REGION_MISSING, "location_z");
        return 0;
    }
    pos.z = node->GetFloat("location_z");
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
    // Read camera_count and each required camera0..cameraN-1 index for this region sphere.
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
void WriteText(void* f, const char* fmt, ...);
const char* EventTypeName(int type);

// Writes a "table region_sphere" block: location_x/y/z, radius and group, an "event<n>" line per set event bit (by
// EventTypeName), event_type_sanity (both words in hex), camera_count and a "camera<j>" line per camera. Nothing calls
// it, so the linker strips it; only its strings remain in the game.
static void SaveRegionSphere(void* file, const RegionSphere* region) {
    WriteText(file, "table region_sphere\r\n");
    WriteText(file, "\tlocation_x\t%.3f\r\n", region->pos.x);
    WriteText(file, "\tlocation_y\t%.3f\r\n", region->pos.y);
    WriteText(file, "\tlocation_z\t%.3f\r\n", region->pos.z);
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

// Resets a camera region sphere to the origin with radius 10, group 2,
// no cameras and an empty event mask.
void RegionSphere::Reset(void) {
    pos.x = 0.0f;
    pos.y = 0.0f;
    pos.z = 0.0f;
    radius = 10.0f;
    memset(events, 0, sizeof(events));
    cameraCount = 0;
    group = 2;
}

// The distance in meters selects a center-line segment and a fraction
// along it. The two endpoints give the interpolated X and Y.
void GetLinePointAt(CenterLine* src, f32* out, f32 at) {
    ILPos pos = src->convert_meters_to_ilpos(at);
    f32 t = pos.t;
    IdealPoint* q = pos.seg;
    f32 x = q->pos.x;
    out[0] = Lerp(x, q->next->pos.x, t);
    f32 y = q->pos.y;
    out[1] = Lerp(y, q->next->pos.y, t);
}


// Unused: would search a stretch of course, even one that crosses the lap boundary, for where it meets a
// camera region's circle. It would halve the stretch again and again, keeping the end whose squared distance
// from the center is closer to the squared radius, and give the distance along the course at an end close
// enough to the circle, or at the first end once the stretch is tiny. No course has TV camera regions. If no
// segment crossed a circle, the region setup would search once on each side of the nearest point of the course.
f32 FindTrackCircleIntersection(CenterLine* track, const f32* center, f32 a, f32 b, f32 radius_squared) {
    V2 qa;
    V2 qb;
    f32 wrap = track->line->Length(0);
    if (a > b) {
        f32 span = b - (a - wrap);
        if (Sq(span) < kRegionEpsilonSq) {
            return a;
        }
    } else {
        f32 span = b - a;
        if (Sq(span) < kRegionEpsilonSq) {
            return a;
        }
    }
    ILPos pa = track->convert_meters_to_ilpos(a);
    pa.Pos(&qa);
    V2C da(qa.x - center[0], qa.y - center[1]);
    f32 ea = (f32)AbsD(radius_squared - Len2(da.x, da.y));
    if (ea < kRegionEpsilonSq) {
        return a;
    }
    ILPos pb = track->convert_meters_to_ilpos(b);
    pb.Pos(&qb);
    V2C db(qb.x - center[0], qb.y - center[1]);
    f32 eb = (f32)AbsD(radius_squared - Len2(db.x, db.y));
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

// Unused without region spheres. Would pass the sampled center line point to the silent CamRegionPrint.
void LogCamLongitude(const char* name, CenterLine* src, f32 x) {
    f32 v[2];
    GetLinePointAt(src, v, x);
    CamRegionPrint("  %s: %.3f  (%.3f, %.3f)", name, x, v[0], v[1]);
}

// Tests whether x lies strictly between a and b in either order, excluding both endpoints.
int IsStrictlyBetween(f32 x, f32 a, f32 b) {
    if (a < b) {
        return a < x && x < b;
    }
    return a > x && x > b;
}

// Tests whether x lies between a and b in either order, including both endpoints.
int IsBetweenInclusive(f32 x, f32 a, f32 b) {
    return x == a || x == b || IsStrictlyBetween(x, a, b);
}
// V2, ILPos and CenterLine: game/idealline.h.

int IsBetweenInclusive(f32 x, f32 a, f32 b);
void GetLinePointAt(CenterLine* src, f32* out, f32 at);
void LogCamLongitude(const char* name, CenterLine* src, f32 x);

// Works out this region's heading windows on `line`: where the sphere's circle crosses the line
// (two crossings = one window, four = two), falling back to the nearest line point +- radius.
void CamRegion::Prepare(CenterLine* line) {
    V2C center(cam->pos.x, cam->pos.z);
    V2 s;
    V2 e;
    V2 dir;
    V2 rel;
    f32 sol[2];
    V2 pt;
    f32 wrap;
    f32 rad = cam->radius;
    wrap = line->GetLine()->Length(0);
    f32 r2 = Sq(rad);
    line->il.mode = camera_group_to_line_mode(cam->group);
    IdealPoint* first = line->GetLine()->Points();
    IdealPoint* seg;
    int k = 0;
    int done = 0;
    seg = first;
    // Walk the ideal line segments and solve the quadratic line-circle intersection against this camera's radius.
    do {
        int n = 0;
        double d;
        f32 m;
        seg->PosAt(0.0f, &s);
        seg->PosAt(1.0f, &e);
        CalculateVectorDifference(&dir, &e, &s);
        f32 a = Sq(dir.x) + Sq(dir.y);
        rel.x = s.x - center.x;
        rel.y = s.y - center.y;
        f32 b = 2.0f * Dot2D(rel.x, rel.y, dir.x, dir.y);
        f32 c = Sq(rel.x) + Sq(rel.y) - r2;
        f32 disc = Sq(b) - 4.0f * a * c;
        d = AbsD(a);
        m = (f32)d;
        if (!(m <= FLT_EPSILON) && disc > 0.0f) {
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
    // If no segment crossed the circle directly, fall back to binary-searching around the nearest track longitude.
    if (k == 0) {
        CamRegionPrint("failed to find intersection, using lame method");
        ILPos pos;
        line->Locate(&center, 0, &pos, 0);
        f32 mid = pos.Dist();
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
    // Test the first midpoint. Rotate the crossings, swap the endpoints or drop the second interval as needed.
    GetLinePointAt(line, &pt.x, 0.5f * (longitudes[0] + longitudes[1]));
    if (CalculateDistanceSquared(&pt, &center) > r2) {
        if (dual) {
            GetLinePointAt(line, &pt.x, 0.5f * (longitudes[1] + longitudes[2]));
            if (CalculateDistanceSquared(&pt, &center) > r2) {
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

// Tests whether x is in the window from a to b on a loop of length m: a window with a above b wraps past m, and a equal
// to b counts as the whole loop.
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
// How strongly this region applies to the car, into *weight; 0, and not usable, when it has no cameras or `type` is
// neither -1 (any) nor its group. When longitudes are used and the car is inside them the weight is 1 and the region
// is usable; otherwise the weight is 1 within the sphere's radius and falls as 1 / (1 + metres past it). Returns
// whether the region is usable (0 also when longitudes are used and the car is outside them).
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
        f32 wrap = car->src->Ideal()->line->len[0];
        if (IsInWrappedRange(gCamRegionLongitude, longitudes[0], longitudes[1], wrap) ||
            (dual && IsInWrappedRange(gCamRegionLongitude, longitudes[2], longitudes[3], wrap))) {
            *weight = 1.0f;
            return 1;
        }
        ok = 0;
    }
    f32 d = PSVECDistance(&car->mtx.pos, &cam->pos) - cam->radius;
    if (d <= 0.0f) {
        *weight = 1.0f;
    } else {
        *weight = 1.0f / (1.0f + d);
    }
    return ok;
}

// Unused: would load one TV camera shot, skipping any that lacks a position, field of view or shot type. No
// course supplies a TV camera. At either end of a shot it would use the newer field of view if supplied,
// otherwise three quarters of the older value. Some shot types would add shake or vibration to the view.
// Only a complete second position would make a moving shot. Missing end settings, including the field
// of view, would keep their starting values.
int TvCamera::Load(ValueNode* node) {
    if (node->Has("x") && node->Has("y") && node->Has("z") && (node->Has("fov") || node->Has("new_fov")) &&
        node->Has("type")) {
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
        // kTvCamFunkyFov, kTvCamShakey, kTvCamRumble, kTvCamFocusBlur
        u32 bits = funky;
        int s = shakey ? 2 : 0;
        int r = rumble ? 4 : 0;
        int b = blur ? 8 : 0;
        flags = bits | s | r | b;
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

const char* CamTypeName(int type);
const char* BoolName(int v);

// Writes the TV camera as a "table cam" block: its type name, funky_fov, shakey, rumble and focus_blur, x, y, z, ex_1
// to ex_3 and new_fov, then the _a end values when it moves, and last "NICE_CAMERA_NAME". Nothing calls it, so the
// linker strips it; only its strings remain in the game.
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

// Zeroes gCamCycles and sets the first view and count of cycles 1 to 4 (0/1, 1/1, 2/3, 5/3), then loads the camera
// file (LoadCamera3Val).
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

// Reloads camera stats and sets the last type to 0x12. No US camera file supplies regions to rebuild.
void ResetTvCamera(void) {
    ReloadCameraStats();
    gLastTvCameraType = 0x12;
}

// Empty physics camera hook in camera manager cleanup.
void PhysCameraEnd(void) {}

// When a cycle request is pending and the camera is not resetting, moves the current view of the camera's cycle to the
// next (back to 0 at the end), and resets the camera if the cycle has more than one view. Always clears the request.
// Never advances in the US game: the only requests that could reach a cycle mode are the replay's actions 8 to 10,
// and its action list never holds them.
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

// Forwards the TV camera mode and record to the updater on the unused jump camera path.
void UpdateTvCameraMode(int mode, CamRec* camera) { UpdateTvCamera(mode, camera); }

// Maps camera modes 0xB to 0xF to camera cycles 0 to 4; any other mode gives 6.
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



// Camera modes used here (names: CamMode in cammgr.h; setters checked across src). Debug keys: no pad sends them.
// 0 kCamCarPose, in-car view with dashboard; 1 kCamCarMounted and 2 kCamFrame, both the UpdateCameraFrame truck
//   mount (2 draws the wheels and suspension): set only by debug keys F1 to F3, so never.
// 4 chase camera: the one race camera to select (gameloop.cpp racing_camera_tab) and the replay's default. 5: set
//   by the crash orbit camera (racerslot.cpp) while it circles the crashed player truck (one view), and by key F5.
// 7 kCamDown, a chase camera: replay d-pad down. 0xB kCamTv: unused (see top). 0xC to 0xE kCamLeft, kCamRight,
//   kCamUp: replay d-pad left, right, up (cycles 1 to 3). 0xF: cycle 4, never set.
// View types (CamCycleView::type) use the same numbers, except 34: a fixed mount, not a mode (modes stop at 0x21).
// The view's draw flags for `mode` (world.cpp: 1 truck body, 2 suspension, 4 truck shadow, 8 dashboard), for the
// viewed truck. Modes 0xC to 0xF take them from their cycle's current view; gTvCamInCar (only the unused TV in-car
// camera) gives 8.
u32 GetCameraModeFlags(int mode) {
    int t = CameraModeToCycleIndex(mode);
    u32 f = 0;
    if (gTvCamInCar) {
        f |= 8;
    } else if (t != 6 && t != 0) {
        CamCycle* c = &gCamCycles[t];
        CamCycleView* v = &gCamCycleViews[c->cur + c->first];
        if (!v->hidesCarBody) {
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

// Stores the camera cycle request for view zero. Other views leave the pending request unchanged.
void SetPrimaryCameraCycleRequest(int view, u8 requested) {
    if (view == 0) {
        gCameraCycleRequested = requested;
    }
}



// Poses `camera` from the current view of cycle `ci`: type 34 mounts it on the truck at the view's offset, rotation
// and fov; 0, 2 and the chase modes run those cameras. Only the replay's left, right and up views (cycles 1-3) run.
void camera_car(CamRec* camera, int ci) {
    CamCycle* cyc = &gCamCycles[ci];
    CamCycleView* v = &gCamCycleViews[cyc->first + cyc->cur];
    switch (v->type) {
    case 34: {
        camera->pose = camera->carFrame;
        ValMatrix f;
        f.pos.x = v->off.x;
        f.pos.y = v->off.y;
        f.pos.z = v->off.z;
        SetRotVec(&f.rot, RVec3(DegToRad(v->rot.x), DegToRad(v->rot.y), DegToRad(v->rot.z)));
        MulRigidMtx(&camera->pose, f, &camera->carFrame);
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
            UpdateChaseCameraForMode(
                v->type, gCamCycleViews[cyc->first + (cyc->count + cyc->cur - 1) % cyc->count].type, camera);
        }
        break;
    }
    default:
        DebugPrint("camera_car: unexpected camera type %d", v->type);
        UpdateChaseCameraUsingPreviousMode(4, camera);
        break;
    }
}
// Saving the edited camera set (dead in the shipped build; only its strings remain).
void SaveCameraFiles(const char* qrs, const char* val, const char* txt);

// Unused camera save wrapper retained for its filenames qcamera3.qrs, qcamera3.val and camera3.txt.
static void SaveCameras(void) {
    SaveCameraFiles("qcamera3.qrs", "qcamera3.val", "camera3.txt");
}
