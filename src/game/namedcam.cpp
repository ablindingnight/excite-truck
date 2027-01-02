// Supplies camera views for loading tips and the Tutorial challenge list, and moves the camera
// around the truck at the end of a race or task.
// Camera setup clears old transitions and reads positions, directions and fields of view from
// camera3.val. A lookup takes the first matching name, ignoring case. The US tables use namedcam
// entries, including rddefault and house. Setup sets the house field of view to 85 degrees.
// Loading tips look up both ends of each shot. The Tutorial list switches straight to challist,
// using rddefault if the name is missing.
// Each player's finish display starts a two-second move. The display selects this view only
// when the player no longer controls the truck. Tutorial results can also use the moving view.
// The move blends from an updated driving view toward a point swinging around the truck.
// That point stays at least four metres above the ground. Two views narrow the angle as the move
// progresses. The tips camera takes over more than four seconds after the whole event ends.
// Tutorial measures its four seconds from the first task result and uses a saved tips view.
// Unused: a layout's two-second camera move needs lightweight menus. The game runs full menus
// and no US layout names a camera. The Tutorial list skips its optional one-second move.
// Talks to: physcam, cammgr, loading, overlay, tutorial, uiapi, amaster, ground.
#include "game/camfov.h"
#include "game/namedcam.h"
#include "game/world.h"
#include "game/amaster.h"
#include "game/loading.h"
#include "game/cammgr.h"
#include "game/quat.h"
#include "game/physics.h"
#include <stdio.h>
#include "game/valmatrix_mul.h"
#include "game/common.h"
#include "game/heading.h"
#include "game/phystask.h"
#include "game/ground.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/camblend.h"
#include <revolution/MTX/vec.h>
#include "game/rmtx.h"
#include <string.h>
#include "game/camrec.h"
#include "game/math_types.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/rotvec.h"
#include "game/mat3_inl.h"
#include "game/clamp01.h"
#include "game/ease.h"
#include <math.h>
#include "game/nearzero.h"
#include "game/vec3_inl.h"
#include "game/floatops.h"

// A named camera setup ("namedcam" entries in the camera file).
struct NamedCam {
    // Leaves the live camera and 48 stored cameras at their static initial values.
    NamedCam(void) {}
    // Set to 1 where a camera is made; never read.
    u8 valid;       // offset 0x0
    u8 pad1[0x3];
    ValMatrix pose;   // offset 0x4
    // Field of view in radians (the camera file's "fov" is used as is).
    f32 fov;        // offset 0x34
    // strncpy with 16: a name of 16 or more characters is left without a NUL.
    char name[16];  // offset 0x38
};

// Camera definition reader (only the slot used here is named).

// A timed camera transition slot (0x50).
// A timed camera transition: the start and end rotations as quaternions (x, y, z, w), positions and
// fields of view, the duration and the start time.
struct CamShot {
    // Leaves the static camera transitions inactive until a transition records its endpoints and sets active.
    CamShot(void) {}
    u8 active;       // offset 0x0
    u8 pad1[3];
    Quat q0;       // offset 0x4
    Quat q1;       // offset 0x14
    ValVec3 p0;      // offset 0x24
    ValVec3 p1;      // offset 0x30
    f32 fov0;        // offset 0x3C
    f32 fov1;        // offset 0x40
    // dur and start are in seconds of gPhysicsTime.
    f32 dur;         // offset 0x44
    f32 start;       // offset 0x48
    // Always 0x22 (all three callers), so the end pose is never re-read from GetCamPose.
    s32 camMode;     // offset 0x4C
};

static CamShot gNamedCamTransitions[kWorldViewSlots];
static NamedCam gLiveNamedCam;
static NamedCam gNamedCams[48];
static CamRec gReturnCamRecords[kWorldViewSlots];
static ValMatrix gReturnToCarCamFrames[kWorldViewSlots];

NamedCam* gDefaultCam;
NamedCam* gHouseNamedCam;
s32 gNamedCamCount;

// Accepts only camera modes 4, 5, 6, 9 and 23 for the return to the car camera.
int IsCameraModeAllowed(int mode) {
    return mode == 4 || mode == 5 || mode == 6 || mode == 9 || mode == 23;
}

f32 GetCamTransitionProgress(int i);

// Starts transition `slot` from pose a to pose b over `dur` (nothing to do when they already match).
void StartNamedCamTransition(const ValMatrix* from, const ValMatrix* to, int slot, int camMode, f32 fovA, f32 fovB,
                             f32 dur) {
    if (FAbs(fovA - fovB) <= FLT_EPSILON) {
        int same = NearZero(PSVECSquareDistance(&from->pos, &to->pos));
        if (same) {
            same = NearZero(PSVECSquareDistance(&from->rot.x, &to->rot.x));
        }
        if (same) {
            same = NearZero(PSVECSquareDistance(&from->rot.y, &to->rot.y));
        }
        if (same) {
            same = NearZero(PSVECSquareDistance(&from->rot.z, &to->rot.z));
        }
        if (same) {
            return;
        }
    }
    gNamedCamTransitions[slot].dur = dur;
    gNamedCamTransitions[slot].start = gPhysicsTime;
    MtxToQuat(from->rot, &gNamedCamTransitions[slot].q0);
    gNamedCamTransitions[slot].p0.x = from->pos.x;
    gNamedCamTransitions[slot].p0.y = from->pos.y;
    gNamedCamTransitions[slot].p0.z = from->pos.z;
    gNamedCamTransitions[slot].fov0 = fovA;
    MtxToQuat(to->rot, &gNamedCamTransitions[slot].q1);
    gNamedCamTransitions[slot].p1.x = to->pos.x;
    gNamedCamTransitions[slot].p1.y = to->pos.y;
    gNamedCamTransitions[slot].p1.z = to->pos.z;
    gNamedCamTransitions[slot].fov1 = fovB;
    gNamedCamTransitions[slot].camMode = camMode;
    gNamedCamTransitions[slot].active = 1;
}

// Name of the default named-camera set (also the format for generated default camera names).
const char* gDefaultNamedCamName = "rddefault";

// Gives the current pose and field of view of transition slot. Unless its camMode is 0x22 (no camera mode), the end
// pose is first taken from GetCamPose. Past the end (or at a negative progress, printed as a clock loop) it gives the
// end pose and clears active; otherwise it slerps the rotation and lerps the position and fov by Ease(progress).
void InterpolateCameraPose(ValMatrix* out, f32* fov, int slot) {
    f32 t = GetCamTransitionProgress(slot);
    int camMode = gNamedCamTransitions[slot].camMode;
    if (camMode != 0x22) {
        ValMatrix p;
        f32 f;
        GetCamPose(slot, camMode, &p, &f);
        MtxToQuat(p.rot, &gNamedCamTransitions[slot].q1);
        gNamedCamTransitions[slot].p1 = p.pos;
        gNamedCamTransitions[slot].fov1 = f;
    }
    if (t >= 1.0f || t < 0.0f) {
        if (t < 0.0f) {
            DebugPrint("physcam: Clock looped during camera transition!!!");
        }
        WriteQuaternionMatrix(out->rot, &gNamedCamTransitions[slot].q1);
        out->pos.x = gNamedCamTransitions[slot].p1.x;
        out->pos.y = gNamedCamTransitions[slot].p1.y;
        out->pos.z = gNamedCamTransitions[slot].p1.z;
        *fov = gNamedCamTransitions[slot].fov1;
        gNamedCamTransitions[slot].active = 0;
        return;
    }
    f32 e = Ease(t);
    Quat q;
    QuatSlerp(&q, &gNamedCamTransitions[slot].q0, &gNamedCamTransitions[slot].q1, e);
    const CamShot* s = &gNamedCamTransitions[slot];
    WriteQuaternionMatrix(out->rot, &q);
    // Interpolate the camera position along the eased curve between start and end poses.
    ValVec3 v;
    v.Set(Lerp(s->p0.x, s->p1.x, e),
          Lerp(s->p0.y, s->p1.y, e),
          Lerp(s->p0.z, s->p1.z, e));
    out->pos.x = v.x;
    out->pos.y = v.y;
    out->pos.z = v.z;
    *fov = Lerp(s->fov0, s->fov1, e);
}

// Returns the first of the gNamedCamCount named cameras whose name matches, ignoring case, or 0 when none does.
NamedCam* FindNamedCamera(const char* name) {
    NamedCam* c = gNamedCams;
    for (int i = 0; i < gNamedCamCount; i++) {
        if (!strcasecmp(c->name, name)) {
            return &gNamedCams[i];
        }
        c++;
    }
    return 0;
}

void LoadCameraPose(NamedCam* camera, ValueNode* reader, int n);

// Reads one named camera and remembers the special "house" and default ones.
void ReadNamedCamera(ValueNode* reader, const char* def) {
    const char* name = reader->GetString("name", def);
    NamedCam* camera = &gNamedCams[gNamedCamCount++];
    LoadCameraPose(camera, reader, gNamedCamCount);
    strncpy(camera->name, name, 0x10);
    if (!strcasecmp(name, "house")) {
        gHouseNamedCam = camera;
    } else if (!strcasecmp(name, gDefaultNamedCamName)) {
        gDefaultCam = camera;
    }
}

// Zeros the entire named camera transition record for every world view slot.
void ClearNamedCamTransitions(void) {
    CamShot* shot = gNamedCamTransitions;
    for (int i = 0; i < kWorldViewSlots; i++, shot++) {
        memset(shot, 0, sizeof(*shot));
    }
}

// Updates the live pose and field of view from active transition 0 before copying them.
// Progress below zero or at least one selects the endpoint and ends the transition.
void GetCurrentNamedCamPose(ValMatrix* out, f32* fov) {
    if (gNamedCamTransitions[0].active) {
        InterpolateCameraPose(&gLiveNamedCam.pose, &gLiveNamedCam.fov, 0);
    }
    *out = gLiveNamedCam.pose;
    *fov = gLiveNamedCam.fov;
}

// Finds the camera called name (the default camera gDefaultCam if there is none). With blend, starts a 1.0f transition
// from the live camera pose and fov to it; without, copies it into gLiveNamedCam and clears transition slot 0's active.
void SetNamedCamera(const char* name, int blend) {
    NamedCam* c = FindNamedCamera(name);
    if (!c) {
        c = gDefaultCam;
    }
    if (blend) {
        StartNamedCamTransition(&gLiveNamedCam.pose, &c->pose, 0, 0x22, gLiveNamedCam.fov, c->fov, 1.0f);
    } else {
        memcpy(&gLiveNamedCam, c, sizeof(gLiveNamedCam));
        gNamedCamTransitions[0].active = 0;
    }
}

// Finds the camera called name. With mode 1, starts a 2.0f transition to it from the current camera pose and fov
// (GetCameraPoseAndFov(0)); with any other mode, copies it into gLiveNamedCam and clears transition slot 0's active.
void ActivateNamedCamera(const char* name, int mode) {
    NamedCam* c = FindNamedCamera(name);
    if (mode == 1) {
        ValMatrix pose;
        f32 fov;
        GetCameraPoseAndFov(0, &pose, &fov);
        StartNamedCamTransition(&pose, &c->pose, 0, 0x22, fov, c->fov, 2.0f);
    } else {
        memcpy(&gLiveNamedCam, c, sizeof(gLiveNamedCam));
        gNamedCamTransitions[0].active = 0;
    }
}

// loading.cpp's tips camera.

f32 gNamedCamPitch[kWorldViewSlots];  // smoothed pitch per slot

// Where x lies between a and b (0 at a, 1 at b).

// A camera placed relative to the car: position, rotation (axis times angle, in degrees) and field of
// view (degrees).
struct CamOffset {
    Vec pos;
    Vec rot;
    f32 fov;
};

extern const CamOffset kReturnToCarCamOffset;

// At the finish or a Tutorial result, saves the driving view and starts a two-second transition.
// A fallback driving camera replaces the next one if that one is not among the few this move allows,
// or if the truck's collisions are switched off. When selected, the finish view blends from the updated
// driving camera toward a point swinging around the truck. Once the event has been over for more than
// four seconds, the course views used for tips take over.
// Unused: the game also stores a view beside the truck that nothing reads.
void StartReturnToCarCam(int slot) {
    ValMatrix look;
    ValMatrix car;
    ValMatrix rel;
    const CamRec* src = GetCameraRec(slot);
    gReturnCamRecords[slot] = *src;
    gNamedCamPitch[slot] = 0.0f;
    look = gReturnCamRecords[slot].pose;
    if (!IsCameraModeAllowed(gReturnCamRecords[slot].nextMode) || !src->car->nAdded) {
        gReturnCamRecords[slot].nextMode = 4;
        f32 d = GetCameraPitchOffset(gReturnCamRecords[slot].nextMode, 0.0f);
        AddScaledVec3(&look.pos, gReturnCamRecords[slot].carFrame.pos, gReturnCamRecords[slot].carFrame.rot.z, d);
        look.rot.z = gReturnCamRecords[slot].carFrame.rot.z;
        look.rot.y.x = 0.0f;
        look.rot.y.y = 1.0f;
        look.rot.y.z = 0.0f;
        PSVECCrossProduct(&look.rot.y, &look.rot.z, &look.rot.x);
        PSVECNormalize(&look.rot.x, &look.rot.x);
        PSVECCrossProduct(&look.rot.z, &look.rot.x, &look.rot.y);
        PSVECNormalize(&look.rot.y, &look.rot.y);
    }
    car = gReturnCamRecords[slot].carFrame;
    car.rot.y.x = 0.0f;
    car.rot.y.y = 1.0f;
    car.rot.y.z = 0.0f;
    if (1.0f - car.rot.z.y < 0.15f) {
        car.rot.z.x = 0.0f;
        car.rot.z.y = 0.0f;
        car.rot.z.z = 1.0f;
    }
    PSVECCrossProduct(&car.rot.y, &car.rot.z, &car.rot.x);
    PSVECNormalize(&car.rot.x, &car.rot.x);
    PSVECCrossProduct(&car.rot.x, &car.rot.y, &car.rot.z);
    PSVECNormalize(&car.rot.z, &car.rot.z);
    ResetGroundHint(&gReturnCamRecords[slot].camGroundHint);
    CamOffset o = kReturnToCarCamOffset;
    rel.pos.Set(o.pos.x, o.pos.y, o.pos.z);
    f32 scale = src->car->scale;
    ScaleVector(&rel.pos, rel.pos, scale);
    SetRotVec(&rel.rot, RVec3(DegToRad(o.rot.x), DegToRad(o.rot.y), DegToRad(o.rot.z)));
    MulRigidMtx(&gReturnToCarCamFrames[slot], rel, &car);
    CalculateRelativeTransform(&gReturnToCarCamFrames[slot], gReturnToCarCamFrames[slot], &look);
    StartNamedCamTransition(&src->pose, &rel, slot, 0x22, src->fov, DegToRad(o.fov), 2.0f);
}

// Returns elapsed physics time divided by duration for an active transition, without clamping, or -1 if inactive.
f32 GetCamTransitionProgress(int i) {
    if (gNamedCamTransitions[i].active) {
        return (gPhysicsTime - gNamedCamTransitions[i].start) / gNamedCamTransitions[i].dur;
    }
    return -1.0f;
}

// Resets the named camera count and clears the default and house camera pointers before loading a camera file.
void ClearNamedCams(void) {
    gNamedCamCount = 0;
    gDefaultCam = 0;
    gHouseNamedCam = 0;
}

// Handles one camera-file block; returns whether the tag was recognised.
int ReadNamedCameraBlock(ValueNode* reader) {
    if (!strcasecmp(reader->GetName(), "raceday")) {
        ReadNamedCamera(reader, gDefaultNamedCamName);
    } else if (!strcasecmp(reader->GetName(), "house")) {
        ReadNamedCamera(reader, "house");
    } else if (!strcasecmp(reader->GetName(), "namedcam")) {
        ReadNamedCamera(reader, "def_name");
    } else {
        return 0;
    }
    return 1;
}

// Identity pose at the origin with the default fov.
static inline void ResetCam(NamedCam* camera) {
    camera->pose.Identity();
    camera->fov = DegToRad(90.0f);
    camera->name[0] = 0;
}

// Makes sure the default and "house" cameras exist; a missing default gets an identity pose and a 90-degree fov. The
// house camera always gets an 85-degree fov and the name "house"; one added here gets no pose.
void InitDefaultNamedCams(void) {
    NamedCam* c;
    ResetCam(&gLiveNamedCam);
    gLiveNamedCam.valid = 1;
    if (!gDefaultCam) {
        int n = gNamedCamCount;
        c = &gNamedCams[n];
        ResetCam(c);
        gNamedCamCount = n + 1;
        gDefaultCam = c;
        c->valid = 1;
        sprintf(c->name, gDefaultNamedCamName, c, n);
    }
    c = gHouseNamedCam;
    if (!c) {
        int n = gNamedCamCount;
        c = &gNamedCams[n];
        gHouseNamedCam = c;
        gNamedCamCount = n + 1;
        c->valid = 1;
    }
    c->fov = DegToRad(85.0f);
    strcpy(gHouseNamedCam->name, "house");
}

// Looks up a named camera and copies its pose and FOV into the output
// pointers, returning 1 on a hit and 0 otherwise.
int GetNamedCameraPose(const char* name, ValMatrix* out, f32* fov) {
    NamedCam* c = FindNamedCamera(name);
    if (c) {
        *out = c->pose;
        *fov = c->fov;
        return 1;
    }
    return 0;
}

// Moves a camera by a step along its own axes.
static inline void MoveCamLocal(ValMatrix* cam, const ValVec3* step) {
    ValVec3 offset;
    MulVecM(&offset, step, &cam->rot);
    AddVec3(&cam->pos, cam->pos, offset);
}

// Points a camera at a target, level with the ground.
static inline void AimCam(ValMatrix* cam, const ValVec3& eye, const ValVec3& target) {
    CalculateCameraMatrix(cam, eye, target, RVec3(0.0f, 1.0f, 0.0f));
}

// Turns a level matrix to face along (x, z).
static inline void FaceAlong(Mat3* m, f32 x, f32 z) { m->SetRotY((f32)atan2(x, z)); }

// Moves the camera back along its own axis and lowers it for a falling car.
static inline void DropBehind(CamRec* camera, int slot, ValMatrix* frame) {
    ValVec3 back;
    back.x = 0.0f;
    back.y = 0.0f;
    back.z = -8.0f;
    MoveCamLocal(frame, &back);
    ValVec3* vel = &camera->car->vel;
    f32 pitch = vel->y / MaxF(1.0f, PSVECMag(vel));
    if (camera->car->groundedWheels == 0 && vel->y < 0.0f) {
        pitch = LerpRange(
            pitch, 0.0f, 1.25f, 0.25f,
            -(camera->carFrame.pos.y - GetGroundHeightNoHint(camera->carFrame.pos.x, camera->carFrame.pos.z)) / vel->y);
    }
    f32 s = gNamedCamPitch[slot];
    s = Lerp(s, pitch, 0.1f);
    gNamedCamPitch[slot] = s;
    frame->pos.y += 0.65f * (8.0f * s);
}

// Camera for slot `slot` in the chase modes: behind and above the car, swinging round with the
// transition and pitched by the car's climb, blended from the slot's camera; the tips camera from 4 s
// after the race is done (IsArenaOver).
void CalculateNamedCameraBlend(CamRec* camera, int slot) {
    ValMatrix blend;
    ValMatrix frame;
    gReturnCamRecords[slot].target = gReturnCamRecords[slot].nextTarget;
    gReturnCamRecords[slot].mode = gReturnCamRecords[slot].nextMode;
    gReturnCamRecords[slot].car = GetRaceCarRec(gReturnCamRecords[slot].target);
    u8 useCamGround = 0;
    UpdateCamMode(&gReturnCamRecords[slot], &useCamGround, slot);
    if (IsArenaOver()) {
        GetTipsCamera(&camera->pose, &camera->fov);
        return;
    }
    f32 e = Ease(Clamp(GetCamTransitionProgress(slot), 0.0f, 1.0f));
    frame.pos = camera->carFrame.pos;
    FaceAlong(&frame.rot, camera->carFrame.rot.z.x, camera->carFrame.rot.z.z);
    TurnEuler(&frame.rot, RVec3(0.0f, e * DegToRad(150.0f), 0.0f));
    TurnEuler(&frame.rot, RVec3(DegToRad(15.0f), 0.0f, 0.0f));
    DropBehind(camera, slot, &frame);
    frame.pos.y = MaxF(frame.pos.y, GetGroundHeightNoHint(frame.pos.x, frame.pos.z) + 4.0f);
    AimCam(&frame, frame.pos, camera->carFrame.pos);
    f32 tf = DegToRad(60.0f);
    InterpolateCameraMatrix(&blend, &gReturnCamRecords[slot].pose, &frame, e);
    f32 fov = Lerp(gReturnCamRecords[slot].fov, tf, e);
    if (GetPhysViewCount() == 2) {
        fov = 2.0f * (f32)atan(Lerp(1.0f, 0.65f, e) * (f32)tan(fov / 2.0f));
    }
    camera->pose = blend;
    camera->fov = fov;
}

/* The camera-table writer is unused, so the linker strips its code, while the object keeps its strings. */
static void NamedCamWrite(const NamedCam* camera) {
    DebugPrint("table namedcam\r\n");
    DebugPrint("\tname\t%s\r\n", camera->name);
    DebugPrint("\tlocation_x\t%1.3f\r\n", camera->pose.pos.x);
    DebugPrint("\tlocation_y\t%1.3f\r\n", camera->pose.pos.y);
    DebugPrint("\tlocation_z\t%1.3f\r\n", camera->pose.pos.z);
    DebugPrint("\tbasis_x_x\t%1.3f\r\n", camera->pose.rot.x.x);
    DebugPrint("\tbasis_x_y\t%1.3f\r\n", camera->pose.rot.x.y);
    DebugPrint("\tbasis_x_z\t%1.3f\r\n", camera->pose.rot.x.z);
    DebugPrint("\tbasis_y_x\t%1.3f\r\n", camera->pose.rot.y.x);
    DebugPrint("\tbasis_y_y\t%1.3f\r\n", camera->pose.rot.y.y);
    DebugPrint("\tbasis_y_z\t%1.3f\r\n", camera->pose.rot.y.z);
    DebugPrint("\tbasis_z_x\t%1.3f\r\n", camera->pose.rot.z.x);
    DebugPrint("\tbasis_z_y\t%1.3f\r\n", camera->pose.rot.z.y);
    DebugPrint("\tbasis_z_z\t%1.3f\r\n", camera->pose.rot.z.z);
    DebugPrint("\tfov\t%1.3f\r\n", camera->fov);
}

// Reads a camera from reader: location_x/y/z, the nine basis_x_x .. basis_z_z values and fov, then copies "name"
// (empty if missing, 0x10 characters at most) and sets valid to 1. The argument n is not used.
void LoadCameraPose(NamedCam* camera, ValueNode* reader, int n) {
    camera->pose.pos.x = reader->GetFloat("location_x");
    camera->pose.pos.y = reader->GetFloat("location_y");
    camera->pose.pos.z = reader->GetFloat("location_z");
    camera->pose.rot.x.x = reader->GetFloat("basis_x_x");
    camera->pose.rot.x.y = reader->GetFloat("basis_x_y");
    camera->pose.rot.x.z = reader->GetFloat("basis_x_z");
    camera->pose.rot.y.x = reader->GetFloat("basis_y_x");
    camera->pose.rot.y.y = reader->GetFloat("basis_y_y");
    camera->pose.rot.y.z = reader->GetFloat("basis_y_z");
    camera->pose.rot.z.x = reader->GetFloat("basis_z_x");
    camera->pose.rot.z.y = reader->GetFloat("basis_z_y");
    camera->pose.rot.z.z = reader->GetFloat("basis_z_z");
    camera->fov = reader->GetFloat("fov");
    strncpy(camera->name, reader->GetString("name", ""), 0x10);
    camera->valid = 1;
}

// Named camera offset (.rodata), defined after its user.
extern const CamOffset kReturnToCarCamOffset = {{-3.2f, 3.5f, 9.1f}, {13.4f, 158.2f, -22.8f}, 42.3f};
