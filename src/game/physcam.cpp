// Physics camera (0x80270AE8-0x80273B4C): the camera definitions file ("camera3.val") with its
// cam/radius/group/event/fov/shakey/rumble fields, camera region lookup ("find_best_region"), pit-mode
// checks and the angle/range helpers. Written against raw field offsets; the large routines and the
// static-array initialiser are still stubs. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/carbody.h"
#include "game/raceopts.h"
#include <revolution/MTX/vec.h>
#include "game/camrect.h"
#include "game/camrec.h"
#include "game/idealline.h"
#include "game/deity.h"
#include "game/math_types.h"
#include <string.h>

#define F32(p, o) (*(f32*)((u8*)(p) + (o)))
#define S32(p, o) (*(s32*)((u8*)(p) + (o)))
#define U32(p, o) (*(u32*)((u8*)(p) + (o)))
#define U8(p, o) (*(u8*)((u8*)(p) + (o)))
#define PTR(p, o) (*(u8**)((u8*)(p) + (o)))

// A position on a camera path: the segment and how far along it.
#include "game/ilpos.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
LineFollower* GetUtilCenterline(void);
ILPos ConvertMetersToIdealLinePos(LineFollower* f, f32 m);  // idealline: returns the ILPos by value
void TileCamRegionLongitudes(LineFollower* line, u32 id);
void LoadCameraFile(const char* path);
void fn_80271624(int mode, u8* p);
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

// Camera type names, indexed by type (see GetCameraTypeIndex).
const char* gCameraTypeNames[19] = {
    "FIXED", "PAN", "ZOOM", "CLOSEUP", "CHASE", "IN_CAR", "TWIRL", "WHEEL", "REV_WHEEL", "BUTT",
    "HELI", "MAX", "R_FIXED", "S_PAN", "S_ZOOM", "S_CLOSEUP", "HOOD", "FLYCAM", "REPORT_ME",
};

// DUMP_DATA lbl_80346BA0 {s32,u8[4],f32[3],f32[3],f32,u8,u8,u8[2]}
CamView lbl_80346BA0[8] = {
#include "dumpdata/lbl_80346BA0.inc"
};

f32 lbl_8055C598 = -1.0f;  // focus distance override (< 0: use the target)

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
    virtual int Weight(u8* car, f32* weight, int type);
    virtual void Prepare(u8* car);
};

// Array name/original source representation unproven; exact physical extent required.
typedef char RegionLongitudeExtentMustRemain28[(sizeof(CamRegion) == 0x1C) ? 1 : -1];

// A "region_sphere" table from the camera file (0x60); camera regions point at these.
class RegionSphere {
public:
    RegionSphere(void) { Reset(); }
    void Reset(void);
    int Load(ValueNode* t);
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
    int Load(ValueNode* t);
    f32 pos[3];      // offset 0x0, x/y/z
    f32 ex[3];       // offset 0xC, ex_1..ex_3
    f32 fov;         // offset 0x18
    u8 moves;        // offset 0x1C, has an "_a" end pose
    u8 flags;        // offset 0x1D, 1 funky_fov, 2 shakey, 4 rumble, 8 focus_blur
    u8 pad1E[2];
    f32 from[3];     // offset 0x20
    f32 to[3];       // offset 0x2C, x_a/y_a/z_a
    f32 exFrom[3];   // offset 0x38
    f32 exTo[3];     // offset 0x44, ex_1_a..ex_3_a
    f32 fovFrom;     // offset 0x50
    f32 fovTo;       // offset 0x54, new_fov_a / fov_a
    s32 type;        // offset 0x58
    u8 pad5C[4];
};

// A camera cycle: how many views it has and which one is current.
struct CamCycle {
    u8 pad0[0x4];   // offset 0x0
    s32 first;      // offset 0x4, index of the first view in lbl_80346BA0
    s32 count;      // offset 0x8
    s32 cur;        // offset 0xC
    u8 pad10[0x4];  // offset 0x10
};


ModuleTag lbl_8055F538;
static inline f32 DegToRad(f32 d) { return 0.017453292f * d; }
static inline f32 PcSq(f32 v) { return v * v; }  /* Helper name unproven */
static inline f32 PcLerp(f32 a, f32 b, f32 t) { return a + t * (b - a); }  /* Helper name unproven */
f32 lbl_8055F540 = DegToRad(18.75f);
f32 lbl_8055F544 = DegToRad(112.5f);
s32 lbl_8055F548;  // TV camera count
s32 lbl_8055F54C;  // last TV camera type
s32 gCamRegionSphereCount;  // region spheres loaded
s32 gCamRegionCount;  // regions prepared
u8 lbl_8055F558;
static CamCycle lbl_8049A258[5];
static TvCamera lbl_8049A2C8[200];
static RegionSphere lbl_8049EDC8[32];
static CamRegion gCamRegions[32];
extern "C" const f32 lbl_8055F560;
extern "C" u8 lbl_8055F564;
extern "C" f32 lbl_8055F568;  // car heading

extern "C" int CameraModeToCycleIndex(int x);


extern "C" {

void CamRegionPrint(const char* fmt, ...) {}

u32 GetCurrentEventType(void) { return fn_801E87A8()->type; }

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
        lbl_8055F564 = check;
        CamRegionPrint("Preparing regions (%d)", gCamRegionSphereCount);
        cam = lbl_8049EDC8;
        for (int i = 0; i < gCamRegionSphereCount; i++) {
            CamRegionPrint("  Region %d:", i);
            CamRegionPrint("  ...is ok for event type");
            CamRegion* r = &gCamRegions[gCamRegionCount];
            r->cam = cam;
            if (check) {
                r->CamRegion::Prepare((u8*)line);
            }
            gCamRegionCount++;
            cam++;
        }
        if (!gCamRegionCount) {
            CamRegionPrint("Found no regions!  Using only region 0");
            gCamRegions[0].cam = lbl_8049EDC8;
            if (check) {
                gCamRegions[0].Prepare((u8*)line);
            }
            gCamRegionCount = 1;
        }
    }
}

int fn_80270D1C(int x) {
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

static inline f32* AngleLo(AngleRef* r) { return r->alt ? &r->track->longitudes[2] : &r->track->longitudes[0]; }
static inline f32* AngleHi(AngleRef* r) { return r->alt ? &r->track->longitudes[3] : &r->track->longitudes[1]; }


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

// Collects the usable regions for `car`, then (when id bit 8 is set) makes each camera group's
// heading windows tile the full circle: sorted by start, neighbours meet halfway.
void TileCamRegionLongitudes(LineFollower* line, u32 id) {
    AngleRef refs[64];
    PrepareCameraRegions(line, id);
    if (id & 0x100) {
        for (int g = 0; g < 3; g++) {
            int n = 0;
            int i;
            for (i = 0; i < gCamRegionCount; i++) {
                if (g == fn_80270D1C(gCamRegions[i].cam->group)) {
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

void DebugPrint(const char* fmt, ...);  // debug print
int fn_801B526C(void);
ILPos fn_80136414(const LineFollower* f, u32 x);  // idealline: returns the ILPos by value
u32 GetAbsoluteIlpos(LineFollower* f, const ILPos* p);

// find_best_region: the camera record (index into lbl_8049EDC8) whose region suits `car` best for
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
    if (lbl_8055F564) {
        IdealFollower* track = ((DeityCar*)car->src)->Ideal();
        f32* heading = &lbl_8055F568;
        if (fn_801B526C()) {
            ILPos pos = fn_80136414(track, car->f2678);
            *heading = pos.seg->dist + pos.seg->len * pos.t;
        } else {
            ILPos pos = fn_80136414(track, GetAbsoluteIlpos(track, &track->il));
            *heading = pos.seg->dist + pos.seg->len * pos.t;
        }
    }
    r = gCamRegions;
    for (int i = 0; i < gCamRegionCount; i++) {
        f32 w = 0.0f;
        if (r->CamRegion::Weight((u8*)car, &w, type)) {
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
    return (u32)((u8*)gCamRegions[bestIdx].cam - (u8*)lbl_8049EDC8) / sizeof(RegionSphere);
}

int ResourceExists(const char* name);  // file exists
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
void fn_80277740(void);
int ReadNamedCameraBlock(ValueNode* t);  // named camera table (namedcam.cpp)
void InitDefaultNamedCams(void);

// Loads the camera file: TV cameras ("cam"), region spheres ("region_sphere") and named cameras.
// Without it, falls back to the old camera2.val (TV cameras only).
void LoadCameraFile(const char* path) {
    gCamRegionSphereCount = 0;
    lbl_8055F548 = 0;
    fn_80277740();
    if (ResourceExists(path)) {
        ValueTable* t = LoadValueTable(path);
        ValueNode* n;
        for (int i = 0; (n = t->GetChild(i)) != 0; i++) {
            if (!strcasecmp(n->GetName(), "cam")) {
                if (lbl_8049A2C8[lbl_8055F548].Load(n)) {
                    lbl_8055F548++;
                }
            } else if (!strcasecmp(n->GetName(), "region_sphere")) {
                if (lbl_8049EDC8[gCamRegionSphereCount].Load(n)) {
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
                if (lbl_8055F548 < 200) {
                    if (lbl_8049A2C8[lbl_8055F548].Load(n)) {
                        lbl_8055F548++;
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



static inline void VecToRad(f32* o, const f32* v) {
    f32 z = v[2];
    f32 y = v[1];
    f32 x = v[0];
    o[2] = DegToRad(z);
    o[0] = DegToRad(x);
    o[1] = DegToRad(y);
}

void fn_802715C4(f32* out, TvCamera* tv) { VecToRad(out, tv->ex); }

f32 GetTvCameraFov(TvCamera* tv) {
    f32 x = MIN(lbl_8055F544, DegToRad(tv->fov));
    return MAX(x, lbl_8055F540);
}

}  // extern "C"

#include "game/words12.h"
#include "game/ease.h"
// CamFrame: common.h's PlainValMatrix.
extern "C" {
void fn_802704D4(int to, u8* cam);
void TransformPointByMtx(u8* out, const f32* v, const u8* frame);
extern u8 lbl_8055F480;
extern f32 gFreeCamPose[12];    // last camera frame
int RandomIntInRange(int seed, int lo, int hi);  // random int
int IsPhysicsPaused(void);
u32 GetMilliseconds(void);
void GamePanic(const char* fmt, ...);  // fatal
void ResetGroundHint(u8* h);
int SnapToGroundWithHint(u8* h, f32* pos);
f32 GetGroundHeightWithHint(u8* h, f32 x, f32 z);
void UpdateCamShake(u8* shake, u32 t, int a);
void fn_80266070(u8* shake, f32* a, f32* b, f32* c);
void fn_80266170(u8* funky, u32 t, int a, int fresh, f32 fov);
void CalculateEasedPosition(u8* funky, f32* a, f32* b, f32* c, f32* d);
void UpdateCameraRumble(u8* rumble, int a, f32* frame, u8* tv, CarBody* car);
void UpdateTracksideCamera(u8* p, f32* w, u8* tv, f32 fov);
void UpdateCameraOrientation(u8* p, f32 fov, f32 dist, f32 zoom, f32 stiff);
void AdjustCameraForGround(u8* p, f32* move);
void fn_80274E94(u8* p);
void fn_80274EA8(u8* p);
void UpdateCameraPose(u8* p, const f32* w, f32 t);
void AdjustCameraPosition(u8* p, f32 k, f32 dist);
void SetupFixedCameraPose(u8* p);
void fn_80275410(u8* p);
void fn_802756A4(u8* p);
void fn_80275938(u8* p);
void OrbitCameraAroundCar(u8* p, f32 radius, f32 height, f32 speed);
void CalculateCameraPoseFromCarFrame(u8* p);

// The track's pit/route mode (3 = none).
static inline int PitMode(LineFollower* track) {
    IdealPoint* r = track->il.seg;
    return r ? r->type : 3;
}

// Per-frame TV (replay) camera: picks the best region's camera on a region change, eases moving cameras
// along the car's progress through the region, applies shake/funky fov/rumble/focus, then runs the
// camera's type. Without TV cameras it uses a grid-snapped default; with no region, an overhead view.
static inline f32 TvLerp(f32 a, f32 b, f32 k) { return a + k * (b - a); }

static inline void UpdateFixedTvCamera(u8* p, f32 fov, TvCamera* tv) {
    f32 w[3];
    fn_802715C4(w, tv);
    UpdateCameraPose(p, w, fov);
}

// A vector built by its constructor. Retail keeps the blended position and aim each in a stack vector of the helper
// below (written, never read back) before storing them in the camera. Names unproven.
struct TvVec3 : ValVec3 {
    TvVec3(f32 a, f32 b, f32 c) {
        x = a;
        y = b;
        z = c;
    }
};

/* Helper name unproven: out = a + e * (b - a) per component. */
static inline void TvLerp3(f32* out, const f32* a, const f32* b, f32 e) {
    TvVec3 v(TvLerp(a[0], b[0], e), TvLerp(a[1], b[1], e), TvLerp(a[2], b[2], e));
    out[0] = v.x;
    out[1] = v.y;
    out[2] = v.z;
}

/* Helper name unproven: the type 12 camera, like UpdateFixedTvCamera (its w is this helper's local in retail). */
static inline void UpdateAimedTvCamera(u8* p, f32 fov, TvCamera* tv) {
    f32 w[3];
    fn_802715C4(w, tv);
    UpdateTracksideCamera(p, w, (u8*)tv, fov);
}

void fn_80271624(int mode, u8* p) {
    CamRec* r = (CamRec*)p;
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
        group = lbl_8049A258[0].cur + 2;
        break;
    }
    GetCurrentEventType();
    if (lbl_8055F548 > 1) {
        int fresh = 0;
        int idx;
        if (mode == 11) {
            idx = find_best_region(r->car, group);
            if (idx >= 0) {
                r->w14C = idx;
                if (idx != r->w150) {
                    r->w150 = idx;
                    RegionSphere* rs = &lbl_8049EDC8[idx];
                    fresh = 1;
                    r->w148 = rs->cameras[RandomIntInRange(6, 0, rs->cameraCount)];
                }
            }
        } else {
            idx = -1;
        }
        if (idx >= 0) {
            TvCamera* tv = &lbl_8049A2C8[r->w148];
            if (tv->moves) {
                CamRegion* r = &gCamRegions[idx];
                if (lbl_8055F564) {
                    f32 f = 0.0f;
                    f32 h = lbl_8055F568;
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
                    TvLerp3(tv->pos, tv->from, tv->to, e);
                    TvLerp3(tv->ex, tv->exFrom, tv->exTo, e);
                    tv->fov = TvLerp(tv->fovFrom, tv->fovTo, e);
                } else {
                    tv->pos[0] = tv->from[0];
                    tv->pos[1] = tv->from[1];
                    tv->pos[2] = tv->from[2];
                    tv->ex[0] = tv->exFrom[0];
                    tv->ex[1] = tv->exFrom[1];
                    tv->ex[2] = tv->exFrom[2];
                    tv->fov = tv->fovFrom;
                }
            }
            r->pose.origin.x = tv->pos[0];
            r->pose.origin.y = tv->pos[1];
            r->pose.origin.z = tv->pos[2];
            r->vel.x = 0.0f;
            r->vel.y = 0.0f;
            r->vel.z = 0.0f;
            if (lbl_8055F54C != tv->type) {
                ResetGroundHint((u8*)&r->h1EC);
            }
            if (tv->flags & 2) {
                UpdateCamShake((u8*)&r->w160, GetMilliseconds(), IsPhysicsPaused());
                fn_80266070((u8*)&r->w160, (f32*)&r->v4C, (f32*)&r->carFrame.origin, (f32*)&r->carVel);
            } else {
                r->v4C.x = r->carFrame.origin.x;
                r->v4C.y = r->carFrame.origin.y;
                r->v4C.z = r->carFrame.origin.z;
            }
            if (tv->flags & 1) {
                fn_80266170((u8*)&r->w178, GetMilliseconds(), IsPhysicsPaused(), fresh, r->fov);
                r->fov = r->f194 = TvLerp(r->w178.x, r->fov, r->w178.y);
            }
            switch (tv->type) {
            case 1:
                UpdateCameraOrientation(p, DegToRad(tv->fov), -1.0f, -1.0f, 0.0f);
                break;
            case 5: {
                f32 move[3];
                lbl_8055F480 = 1;
                move[0] = 0.4f;
                move[1] = 1.0f;
                move[2] = 0.0f;
                AdjustCameraForGround(p, move);
                break;
            }
            case 4:
                fn_802704D4(4, p);
                break;
            case 2:
                fn_80274E94(p);
                break;
            case 3:
                fn_80274EA8(p);
                break;
            case 12: {
                UpdateAimedTvCamera(p, GetTvCameraFov(tv), tv);
                break;
            }
            case 0: {
                UpdateFixedTvCamera(p, GetTvCameraFov(tv), tv);
                break;
            }
            case 17:
                AdjustCameraPosition(p, tv->ex[0], tv->ex[1]);
                break;
            case 16:
                SetupFixedCameraPose(p);
                break;
            case 7:
                fn_80275410(p);
                break;
            case 8:
                fn_802756A4(p);
                break;
            case 9:
                fn_80275938(p);
                break;
            case 6:
                OrbitCameraAroundCar(p, 6.0f, 1.9f, 1.0f);
                break;
            case 10:
                CalculateCameraPoseFromCarFrame(p);
                break;
            default:
                GamePanic("Unknown camera %d", tv->type);
                break;
            }
            lbl_8055F54C = tv->type;
            if (tv->flags & 1) {
                CalculateEasedPosition((u8*)&r->w178, (f32*)&r->pose.origin, (f32*)&r->pose.origin, (f32*)&r->pose.basis[2].x, (f32*)&r->v4C);
            }
            if (tv->flags & 4) {
                UpdateCameraRumble((u8*)&r->link, IsPhysicsPaused(), (f32*)&r->pose, (u8*)tv, r->car);
            }
            if (tv->flags & 8) {
                f32 d[3];
                d[0] = r->carFrame.origin.x - r->pose.origin.x;
                d[1] = r->carFrame.origin.y - r->pose.origin.y;
                d[2] = r->carFrame.origin.z - r->pose.origin.z;
                f32 focus = PSVECDotProduct((const Vec*)d, &r->pose.basis[2]);
                focus = lbl_8055C598 < 0.0f ? focus : lbl_8055C598;
                r->f1A0 = focus > 5.0f ? focus : 5.0f;
            }
        } else if (idx != -10) {
            CamPose top;  // looking straight down from 1000 above the car (one 0x30 object in retail)
            top.origin.x = 0.0f;
            top.origin.y = 1000.0f;
            top.origin.z = 0.0f;
            top.basis[0].x = 1.0f;
            top.basis[0].y = 0.0f;
            top.basis[0].z = 0.0f;
            top.basis[1].x = 0.0f;
            top.basis[1].y = 0.0f;
            top.basis[1].z = 1.0f;
            top.basis[2].x = 0.0f;
            top.basis[2].y = -1.0f;
            top.basis[2].z = 0.0f;
            TransformPointByMtx((u8*)&r->pose.origin, (f32*)&top.origin, (u8*)&r->carFrame);
            Mat3Mul((Mat3*)&r->pose, &top.Mat(), (Mat3*)&r->carFrame);
            *(CamPose*)gFreeCamPose = r->pose;
        }
    } else {
        r->pose.origin.x = 100.041f * ((f32)(int)(0.5f + (50.0f + r->carFrame.origin.x / 100.041f)) - 50.0f);
        r->pose.origin.z = 100.041f * ((f32)(int)(0.5f + (50.0f + r->carFrame.origin.z / 100.041f)) - 50.0f);
        ResetGroundHint((u8*)&r->h1EC);
        if (!SnapToGroundWithHint((u8*)&r->h1EC, (f32*)&r->pose.origin)) {
            r->pose.origin.y = GetGroundHeightWithHint((u8*)&r->h1EC, r->carFrame.origin.x, r->carFrame.origin.z);
        }
        r->pose.origin.y += 1.5f;
        fn_80274E94(p);
        *(CamPose*)gFreeCamPose = r->pose;
    }
}

// Defined here, below the functions that own the warned* flags: retail's .sbss has those four static locals between
// lbl_8055F558 and these three.
extern const f32 lbl_8055F560 = PcSq(0.01f);
u8 lbl_8055F564;
f32 lbl_8055F568;  // car heading

int GetCameraTypeIndex(const char* name) {
    for (int i = 0; i < 18; i++) {
        if (i != 11 && !strcasecmp(name, gCameraTypeNames[i])) {
            return i;
        }
    }
    return 11;
}

}  // extern "C"
u32 FindEventType(const char* name);
extern "C" {
int sprintf(char* buf, const char* fmt, ...);
int strncmp(const char* a, const char* b, u32 n);
}

#define REGION_MISSING "can't load region sphere - value '%s' is missing!"

int RegionSphere::Load(ValueNode* t) {
    int j;
    int i;
    Reset();
    if (!t->Has("location_x")) {
        CamRegionPrint(REGION_MISSING, "location_x");
        return 0;
    }
    pos[0] = t->GetFloat("location_x");
    if (!t->Has("location_y")) {
        CamRegionPrint(REGION_MISSING, "location_y");
        return 0;
    }
    pos[1] = t->GetFloat("location_y");
    if (!t->Has("location_z")) {
        CamRegionPrint(REGION_MISSING, "location_z");
        return 0;
    }
    pos[2] = t->GetFloat("location_z");
    if (!t->Has("radius")) {
        CamRegionPrint(REGION_MISSING, "radius");
        return 0;
    }
    radius = t->GetFloat("radius");
    group = t->GetInt("group", 2);
    const char* key;
    const char* value;
    for (i = 0; t->GetPair(i, &key, &value); i++) {
        if (!strncmp(key, "event", 5) && key[5] != '_') {
            int type = (u8)FindEventType(value);
            if (type < 32) {
                events[0] |= 1 << type;
            } else {
                events[1] |= 1 << (type - 32);
            }
        }
    }
    if (!t->Has("camera_count")) {
        CamRegionPrint(REGION_MISSING, "camera_count");
        return 0;
    }
    cameraCount = t->GetIntValue("camera_count");
    for (j = 0; j < cameraCount; j++) {
        char name[16];
        sprintf(name, "camera%d", j);
        if (!t->Has(name)) {
            CamRegionPrint(REGION_MISSING, name);
            return 0;
        }
        cameras[j] = t->GetIntValue(name);
    }
    return 1;
}
// The region writer behind the region file (dead in the shipped build; only its strings remain).
/* Helper names unproven */
void WriteText(void* f, const char* fmt, ...);
const char* EventTypeName(int type);

static void SaveRegionSphere(void* f, const RegionSphere* r) {
    WriteText(f, "table region_sphere\r\n");
    WriteText(f, "\tlocation_x\t%.3f\r\n", r->pos[0]);
    WriteText(f, "\tlocation_y\t%.3f\r\n", r->pos[1]);
    WriteText(f, "\tlocation_z\t%.3f\r\n", r->pos[2]);
    WriteText(f, "\tradius\t%.3f\r\n", r->radius);
    WriteText(f, "\tgroup\t%d\r\n", r->group);
    int n = 0;
    for (int i = 0; i < 64; i++) {
        if (r->events[i >> 5] & (1 << (i & 31))) {
            WriteText(f, "\tevent%d\t%s\r\n", n++, EventTypeName(i));
        }
    }
    WriteText(f, "\tevent_type_sanity\t%08x%08x\r\n", r->events[0], r->events[1]);
    WriteText(f, "\tcamera_count\t%d\r\n", r->cameraCount);
    for (int j = 0; j < r->cameraCount; j++) {
        WriteText(f, "\tcamera%d\t%d\r\n", j, r->cameras[j]);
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
    const ILPos& pos = ConvertMetersToIdealLinePos(src, at);
    f32 t = pos.t;
    IdealPoint* q = pos.seg;
    f32 x = q->pos.x;
    out[0] = x + t * (q->next->pos.x - x);
    f32 y = q->pos.y;
    out[1] = y + t * (q->next->pos.y - y);
}

// A 2D point on the track plane.
struct TrackPt {
    f32 x, y;
};

static inline f32 AbsF(f32 v) { return (f32)__fabs(v); }
static inline double AbsD(double v) { return __fabs(v); }

// Finds where the looping path `track` crosses the circle of squared radius `r2` around `c`, between
// path positions a and b (b may have wrapped past the loop end), by bisection.
static inline f32 LerpT(f32 t, f32 a, f32 b) { return a + t * (b - a); }
static inline f32 Half(f32 v) { return v / 2.0f; }

f32 FindTrackCircleIntersection(LineFollower* track, const f32* c, f32 a, f32 b, f32 r2) {
    TrackPt qa;
    TrackPt qb;
    TrackPt da;
    TrackPt db;
    f32 wrap = track->line->len[0];
    if (a > b) {
        f32 span = b - (a - wrap);
        if (span * span < lbl_8055F560) {
            return a;
        }
    } else {
        f32 span = b - a;
        if (span * span < lbl_8055F560) {
            return a;
        }
    }
    const ILPos& pa = ConvertMetersToIdealLinePos(track, a);
    qa.x = LerpT(pa.t, pa.seg->pos.x, pa.seg->next->pos.x);
    qa.y = LerpT(pa.t, pa.seg->pos.y, pa.seg->next->pos.y);
    da.y = qa.y - c[1];
    da.x = qa.x - c[0];
    f32 ea = (f32)AbsD(r2 - (da.x * da.x + da.y * da.y));
    if (ea < lbl_8055F560) {
        return a;
    }
    const ILPos& pb = ConvertMetersToIdealLinePos(track, b);
    qb.x = LerpT(pb.t, pb.seg->pos.x, pb.seg->next->pos.x);
    qb.y = LerpT(pb.t, pb.seg->pos.y, pb.seg->next->pos.y);
    db.y = qb.y - c[1];
    db.x = qb.x - c[0];
    f32 eb = (f32)AbsD(r2 - (db.x * db.x + db.y * db.y));
    if (eb < lbl_8055F560) {
        return b;
    }
    f32 mid;
    if (a > b) {
        mid = Half(b + (a - wrap));
        if (mid < 0.0f) {
            mid += wrap;
        }
    } else {
        mid = Half(a + b);
    }
    if (ea < eb) {
        return FindTrackCircleIntersection(track, c, a, mid, r2);
    }
    return FindTrackCircleIntersection(track, c, mid, b, r2);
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
double sqrt(double x);
int IsBetweenInclusive(f32 x, f32 a, f32 b);
void GetLinePointAt(LineFollower* src, f32* out, f32 at);
void LogCamLongitude(const char* name, LineFollower* src, f32 x);
void* memmove(void* d, const void* s, u32 n);
extern f32 __float_epsilon[];  // epsilon
}

// Works out this region's heading windows on `line`: where the sphere's circle crosses the line
// (two crossings = one window, four = two), falling back to the nearest line point +- radius.
// Actual ring-head query: reads the required line and points fields.
// Name/original source API unproven; no identity-only pointer wrapper.
static inline IdealPoint* RegionRingHead(LineFollower* follower) {
    return follower->line->points;
}

void CamRegion::Prepare(u8* line) {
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
    wrap = ((LineFollower*)line)->line->len[0];
    f32 r2 = rad * rad;
    ((LineFollower*)line)->il.mode = fn_80270D1C(cam->group);
    IdealPoint* first = RegionRingHead((LineFollower*)line);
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
        f32 a = PcSq(dir.x) + PcSq(dir.y);
        rel.x = s.x - center.x;
        rel.y = s.y - center.y;
        f32 b = 2.0f * (rel.x * dir.x + rel.y * dir.y);
        f32 c = PcSq(rel.x) + PcSq(rel.y) - r2;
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
        ((LineFollower*)line)->Locate(&center, 0, &pos, 0);
        f32 mid = pos.seg->dist + pos.seg->len * pos.t;
        f32 lo = mid - rad;
        if (rad > mid) {
            lo += wrap;
        }
        f32 hi = mid + rad;
        if (rad > wrap - mid) {
            hi -= wrap;
        }
        longitudes[0] = FindTrackCircleIntersection((LineFollower*)line, &center.x, lo, mid, r2);
        longitudes[1] = FindTrackCircleIntersection((LineFollower*)line, &center.x, mid, hi, r2);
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
    GetLinePointAt((LineFollower*)line, &pt.x, 0.5f * (longitudes[0] + longitudes[1]));
    d1.y = pt.y - center.y;
    d1.x = pt.x - center.x;
    if (d1.x * d1.x + d1.y * d1.y > r2) {
        if (dual) {
            GetLinePointAt((LineFollower*)line, &pt.x, 0.5f * (longitudes[1] + longitudes[2]));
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
    LogCamLongitude("start_long", (LineFollower*)line, longitudes[0]);
    LogCamLongitude("end_long", (LineFollower*)line, longitudes[1]);
    if (dual) {
        LogCamLongitude("start_long_2", (LineFollower*)line, longitudes[2]);
        LogCamLongitude("end_long_2", (LineFollower*)line, longitudes[3]);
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
int CamRegion::Weight(u8* car, f32* weight, int type) {
    *weight = 0.0f;
    if (!cam->cameraCount) {
        return 0;
    }
    if (type != -1 && type != cam->group) {
        return 0;
    }
    int ok = 1;
    if (lbl_8055F564) {
        f32 wrap = ((DeityCar*)((CarBody*)car)->src)->Ideal()->line->len[0];
        if (IsInWrappedRange(lbl_8055F568, longitudes[0], longitudes[1], wrap) ||
            (dual && IsInWrappedRange(lbl_8055F568, longitudes[2], longitudes[3], wrap))) {
            *weight = 1.0f;
            return 1;
        }
        ok = 0;
    }
    f32 d = PSVECDistance((const Vec*)&((CarBody*)car)->mtx.pos, (const Vec*)cam) - cam->radius;
    if (d <= 0.0f) {
        *weight = 1.0f;
    } else {
        *weight = 1.0f / (1.0f + d);
    }
    return ok;
}
extern "C" {

}  // extern "C"

// One "cam" table: position, extras, field of view ("new_fov", or old-style "fov" * 0.75), type and
// flags, plus an optional end pose ("x_a"...) the camera moves to.
/* Helper name unproven */
static inline void Copy3(f32* d, const f32* s) {
    d[0] = s[0];
    d[1] = s[1];
    d[2] = s[2];
}

/* Helper name unproven */
static inline int CameraEffectValueOf(const int& value) { return value; }
/* Helper name unproven: the complete byte-effect mask calculation. */
static inline int ComposeCameraEffects(int first, int shakey, int rumble, int blur) {
    int s = shakey ? 2 : 0;
    int r = rumble ? 4 : 0;
    int b = blur ? 8 : 0;
    return first | s | r | b;
}
int TvCamera::Load(ValueNode* t) {
    if (t->Has("x") && t->Has("y") && t->Has("z") && (t->Has("fov") || t->Has("new_fov")) && t->Has("type")) {
        pos[0] = t->GetFloat("x");
        pos[1] = t->GetFloat("y");
        pos[2] = t->GetFloat("z");
        if (t->Has("new_fov")) {
            fov = t->GetFloat("new_fov");
        } else {
            fov = 0.75f * t->GetFloat("fov");
        }
        type = GetCameraTypeIndex(t->GetValue("type"));
        ex[0] = t->GetFloat("ex_1", 0.0f);
        ex[1] = t->GetFloat("ex_2", 0.0f);
        ex[2] = t->GetFloat("ex_3", 1.0f);
        int funky = t->GetBool("funky_fov", 0);
        int shakey = t->GetBool("shakey", 0);
        int rumble = t->GetBool("rumble", 0);
        int blur = t->GetBool("focus_blur", 0);
        flags = ComposeCameraEffects(CameraEffectValueOf(funky), shakey, rumble, blur);
        switch (type) {
        case 13:
            type = 1;
            flags |= 2;
            break;
        case 14:
            flags |= 2;
            type = 2;
            break;
        case 15:
            type = 3;
            flags |= 2;
            break;
        case 12:
            type = 0;
            flags |= 4;
            break;
        }
        if (t->Has("x_a") && t->Has("y_a") && t->Has("z_a")) {
            moves = 1;
            Copy3(from, pos);
            Copy3(exFrom, ex);
            fovFrom = fov;
            to[0] = t->GetFloat("x_a", pos[0]);
            to[1] = t->GetFloat("y_a", 20.0f + pos[1]);
            to[2] = t->GetFloat("z_a", pos[2]);
            if (t->Has("new_fov_a")) {
                fovTo = t->GetFloat("new_fov_a");
            } else if (t->Has("fov_a")) {
                fovTo = 0.75f * t->GetFloat("fov_a");
            } else {
                fovTo = fovFrom;
            }
            exTo[0] = t->GetFloat("ex_1_a", exFrom[0]);
            exTo[1] = t->GetFloat("ex_2_a", exFrom[1]);
            exTo[2] = t->GetFloat("ex_3_a", exFrom[2]);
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

static void SaveTvCamera(void* f, const TvCamera* c) {
    WriteText(f, "table cam\r\n");
    WriteText(f, "\ttype\t\t%s\r\n", CamTypeName(c->type));
    WriteText(f, "\tfunky_fov\t\t%s\r\n", BoolName(c->flags & 1));
    WriteText(f, "\tshakey\t\t%s\r\n", BoolName(c->flags & 2));
    WriteText(f, "\trumble\t\t%s\r\n", BoolName(c->flags & 4));
    WriteText(f, "\tfocus_blur\t\t%s\r\n", BoolName(c->flags & 8));
    WriteText(f, "\tx\t\t%1.1f\r\n", c->pos[0]);
    WriteText(f, "\ty\t\t%1.1f\r\n", c->pos[1]);
    WriteText(f, "\tz\t\t%1.1f\r\n", c->pos[2]);
    WriteText(f, "\tex_1\t\t%1.1f\r\n", c->ex[0]);
    WriteText(f, "\tex_2\t\t%1.1f\r\n", c->ex[1]);
    WriteText(f, "\tex_3\t\t%1.1f\r\n", c->ex[2]);
    WriteText(f, "\tnew_fov\t\t%1.1f\r\n", c->fov);
    if (c->moves) {
        WriteText(f, "\tx_a\t\t%1.1f\r\n", c->to[0]);
        WriteText(f, "\ty_a\t\t%1.1f\r\n", c->to[1]);
        WriteText(f, "\tz_a\t\t%1.1f\r\n", c->to[2]);
        WriteText(f, "\tex_1_a\t\t%1.1f\r\n", c->exTo[0]);
        WriteText(f, "\tex_2_a\t\t%1.1f\r\n", c->exTo[1]);
        WriteText(f, "\tex_3_a\t\t%1.1f\r\n", c->exTo[2]);
        WriteText(f, "\tnew_fov_a\t\t%1.1f\r\n", c->fovTo);
    }
    WriteText(f, "NICE_CAMERA_NAME");
}
extern "C" {

void fn_80273354(void) {
    memset(lbl_8049A258, 0, sizeof(lbl_8049A258));
    lbl_8049A258[1].first = 0;
    lbl_8049A258[1].count = 1;
    lbl_8049A258[2].first = 1;
    lbl_8049A258[2].count = 1;
    lbl_8049A258[3].first = 2;
    lbl_8049A258[3].count = 3;
    lbl_8049A258[4].first = 5;
    lbl_8049A258[4].count = 3;
    LoadCamera3Val();
}

void fn_802733C8(void) {
    ReloadCameraStats();
    lbl_8055F54C = 0x12;
}

void fn_802733F0(void) {}

void AdvanceCameraCycle(u8* p) {
    CamRec* r = (CamRec*)p;
    if (!r->b138 && lbl_8055F558) {
        int t = CameraModeToCycleIndex(r->mode);
        if (t != 6) {
            CamCycle* c = &lbl_8049A258[t];
            if (++c->cur >= c->count) {
                c->cur = 0;
            }
            if (c->count > 1) {
                r->b138 = 1;
            }
        }
    }
    lbl_8055F558 = 0;
}

void fn_80273490(int mode, u8* p) { fn_80271624(mode, p); }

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

extern u8 lbl_8055F480;

// HUD/feature flags for the camera used in `mode`.
u32 fn_802734F0(int mode) {
    int t = CameraModeToCycleIndex(mode);
    u32 f = 0;
    if (lbl_8055F480) {
        f |= 8;
    } else if (t != 6 && t != 0) {
        CamCycle* c = &lbl_8049A258[t];
        CamView* v = &lbl_80346BA0[c->cur + c->first];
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

void fn_802735F4(int a, u8 b) {
    if (a == 0) {
        lbl_8055F558 = b;
    }
}

double sin(double x);
double cos(double x);
void TransformPointByMtx(u8* out, const f32* v, const u8* frame);
void CalculateCameraPoseFromCar(u8* p);
void UpdateCameraFrame(u8* p);
void CopyCameraData(int to, int from, u8* cam);
void fn_802704D4(int to, u8* cam);

// Rotation from the rotation vector w (axis * angle), Rodrigues' formula (as camstate's).
static inline void CamRotFromVec(Mat3* r, const f32* w) {
    f32 a = PSVECMag((const Vec*)w);
    if (a > 0.0001f) {
        f32 c;
        f32 zz;
        f32 yy;
        f32 xx;
        f32 zDiag;
        f32 yDiag;
        f32 inv;
        f32 s;
        f32 k;
        f32 y;
        f32 x;
        f32 z;
        inv = 1.0f / a;
        x = inv * w[0];
        y = inv * w[1];
        z = inv * w[2];
        s = (f32)sin(a);
        c = (f32)cos(a);
        xx = x * x;
        yy = y * y;
        zz = z * z;
        k = 1.0f - c;
        r->m[0][0] = c + k * xx;
        r->m[0][1] = y * (k * x) + s * z;
        r->m[0][2] = z * (k * x) - s * y;
        yDiag = c + k * yy;
        r->m[1][0] = y * (k * x) - s * z;
        r->m[1][1] = yDiag;
        r->m[1][2] = z * (k * y) + s * x;
        zDiag = c + k * zz;
        r->m[2][0] = z * (k * x) + s * y;
        r->m[2][1] = z * (k * y) - s * x;
        r->m[2][2] = zDiag;
    } else {
        r->m[0][0] = 1.0f;
        r->m[0][1] = 0.0f;
        r->m[0][2] = 0.0f;
        r->m[1][0] = 0.0f;
        r->m[1][1] = 1.0f;
        r->m[1][2] = 0.0f;
        r->m[2][0] = 0.0f;
        r->m[2][1] = 0.0f;
        r->m[2][2] = 1.0f;
    }
}

/* Helper name unproven */
static inline void Set3f(f32* o, f32 x, f32 y, f32 z) {
    o[0] = x;
    o[1] = y;
    o[2] = z;
}

// Applies the current view of camera cycle `ci` to camera `p`.
void camera_car(u8* p, int ci) {
    CamRec* r = (CamRec*)p;
    CamCycle* cyc = &lbl_8049A258[ci];
    CamView* v = &lbl_80346BA0[cyc->first + cyc->cur];
    switch (v->type) {
    case 34: {
        r->pose = r->carFrame;
        PlainValMatrix f;
        f32 w[3];
        f.origin.x = v->off[0];
        f.origin.y = v->off[1];
        f.origin.z = v->off[2];
        Set3f(w, DegToRad(v->rot[0]), DegToRad(v->rot[1]), DegToRad(v->rot[2]));
        CamRotFromVec(&f.Mat(), w);
        TransformPointByMtx((u8*)&r->pose.origin, (f32*)&f.origin, (u8*)&r->carFrame);
        Mat3Mul((Mat3*)&r->pose, &f.Mat(), (Mat3*)&r->carFrame);
        r->fov = DegToRad(v->fov);
        break;
    }
    case 0:
        CalculateCameraPoseFromCar(p);
        break;
    case 2:
        UpdateCameraFrame(p);
        break;
    case 4:
    case 5:
    case 7: {
        int t = CameraModeToCycleIndex(r->w4);
        if (!(t == 6 || t == 0 || t == ci)) {
            CamCycle* o = &lbl_8049A258[t];
            CopyCameraData(v->type, lbl_80346BA0[o->first + o->cur].type, p);
        } else {
            CopyCameraData(v->type, lbl_80346BA0[cyc->first + (cyc->count + cyc->cur - 1) % cyc->count].type, p);
        }
        break;
    }
    default:
        DebugPrint("camera_car: unexpected camera type %d", v->type);
        fn_802704D4(4, p);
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
extern "C" {

}  // extern "C"
