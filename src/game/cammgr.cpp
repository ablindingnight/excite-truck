// Each view has its own camera. Each video frame the game takes the latest physics state, sets the screen area,
// follows the chosen truck and applies the requested view before shake and sound positioning. Invalid views default to
// chase. The game blends from the last tick's camera position and angle, then sets field of view, rumble and clipping.
// Chase is the only race choice and also runs during the intro and countdown. The game can override chase each frame.
// The finish camera takes over a finisher's view once the game drives the truck. Results also use this camera.
// It swings up to 150 degrees around the truck. Once the race has been over for more than four seconds, it switches to
// the tips camera, which moves between views of the course. Tutorial challenges request the finish camera for four
// seconds after the result. Loading and Tutorial screens use one saved view refreshed from the tips camera. In a single
// live view a wrecked truck still racing under player control gets a slow-motion orbit except in saved view. Versus
// splits left and right with 80% of the usual far clipping distance and no orbit. Turbo Jumps pull chase back. Bumps
// and course events can shake chase for up to half a second per jolt. Another strong enough jolt restarts the shake.
// Replay uses one view. D-pad left, right and up pick truck-mounted cameras. Mirror swaps left and right. Down selects
// another chase view. Release returns to normal chase. Leaving normal chase is immediate. Other switches need over one
// second in the current view, counting only successful controller reads outside HOME and results.
// Unused: grid view (all events use arena screens), debug views including blimp and movie, interludes, the crash
// sound fade, alternate transition poses and TV cameras (no jump camera data or pre-race or post-race TV screens).
#include "game/camfov.h"
#include "game/namedcam.h"
#include "game/world.h"
#include "game/cscript.h"
#include "game/camstate.h"
#include "game/amaster.h"
#include "game/event.h"
#include "game/aidriver.h"
#include "game/interlude.h"
#include "game/vidsetup.h"
#include "game/raceopts.h"
#include "game/mrender.h"
#include "game/valmatrix_mul.h"
#include "game/matrixutil.h"
#include "game/mat3_inl.h"
#include "game/common.h"
#include "game/jumpcam.h"
#include "game/physcam.h"
#include "game/lerpmtx.h"
#include "game/mixer.h"
#include "game/ground.h"
#include "game/cammgr.h"
#include "game/racerslot.h"
#include "game/carinfo.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/random.h"
#include "game/kernel.h"
#include "game/escape.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/carbody.h"
#include "game/rvec.h"
#include <revolution/MTX/vec.h>
#include <string.h>
#include "game/camblend.h"
#include "game/camrec.h"
#include "game/camview.h"
#include "game/idealline.h"
#include "game/deity.h"
#include "game/centerline.h"
#include "game/math_types.h"
#include "game/clamp01.h"
#include "game/blimpcam.h"

#include "game/sound.h"
#include "game/listener.h"

#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/rotvec.h"
#include <math.h>
#include "game/vec3_inl.h"
#include "game/floatops.h"

struct IdealLineRes;

#include "game/ilpos.h"
#include "game/ease.h"
#include "game/dot.h"
#include "game/v2.h"
#include "game/physmsg.h"

void BuildFixedCameraFrame(ValMatrix* rec, const IdealPoint* seg, f32 t, f32 angle);


int GetCamModeFlags(int mode);
void ResetCamShake(CamShake* s);
void ResetFunkyFov(FunkyFov* f);
CamRec* GetCameraRecord(int i);
int HandleCameraZoomEvent(const void* event_data);

// One random shake sample.
struct ShakeEntry {
    // Random radians from +/-gCamShakeMaxX degrees. No US TV camera uses this scale along car velocity.
    f32 x;  // offset 0x0
    // Random radians from +/-gCamShakeMaxY degrees. No US TV camera uses this vertical scale times car speed.
    f32 y;  // offset 0x4
    // Milliseconds to ease to the next sample. The table is filled, but no US TV camera advances it.
    s32 n;  // offset 0x8
};

extern f32 gMaxFunkyFov;

extern f32 gCamShakeMaxX;
extern f32 gCamShakeMaxY;
extern s32 gCamShakeMinTime;
extern s32 gCamShakeMaxTime;

extern ShakeEntry gCamShakeTable[];
extern GameSound* gCameraCheerSound;
extern VolumeHandle* gCrashVolumeHandle;
extern CamRec gCameraRecords[kWorldViewSlots];
extern f32 gCamZoomTimers[kRaceCarSlots];
extern u8 gCrashCameraActive;
extern f32 gCameraFarPlane;

// Resets the supplied camera shake state in place and returns the same pointer.
CamShake* InitCamShake(CamShake* p) {
    ResetCamShake(p);
    return p;
}

// Resets idx, t, x, y, acc and last on s to zero.
void ResetCamShake(CamShake* s) {
    s->idx = 0;
    s->t = s->x = s->y = 0.0f;
    s->acc = 0;
    s->last = 0;
}

// Fills 100 camera shake entries with random X and Y angles in
// radians and a duration, all drawn from random stream 6.
void InitializeShakeEntries(void) {
    ShakeEntry* entry = gCamShakeTable;
    for (int i = 0; i < 100; i++) {
        entry->x = DegToRad(GetRandomFloatInRange(6, -gCamShakeMaxX, gCamShakeMaxX));
        entry->y = DegToRad(GetRandomFloatInRange(6, -gCamShakeMaxY, gCamShakeMaxY));
        entry->n = RandomIntInRange(6, gCamShakeMinTime, gCamShakeMaxTime);
        entry++;
    }
}

// Advances shake s to time now (only noting now while paused): steps through gCamShakeTable as each sample's n runs
// out and eases x and y from the current sample to the next. Only the shakey TV cameras call it (unused, see top).
void UpdateCamShake(CamShake* s, s32 now, int paused) {
    if (paused) {
        s->last = now;
        return;
    }
    s->acc += now - s->last;
    s->last = now;
    while (s->acc > gCamShakeTable[s->idx].n) {
        s->acc -= gCamShakeTable[s->idx].n;
        s->idx = (s->idx + 1) % 100;
    }
    s->t = Ease((f32)s->acc / (f32)gCamShakeTable[s->idx].n);
    ShakeEntry* current_sample = &gCamShakeTable[s->idx];
    ShakeEntry* next_sample = &gCamShakeTable[(s->idx + 1) % 100];
    s->x = Lerp(current_sample->x, next_sample->x, s->t);
    s->y = Lerp(current_sample->y, next_sample->y, s->t);
}

// out = from + dir * s->x, lifted by |dir| * s->y.
void ApplyCamShake(CamShake* s, ValVec3* out, const ValVec3* from, const ValVec3* dir) {
    ValVec3 v;
    ScaleVector(&v, *dir, s->x);
    v.y += s->y * PSVECMag(dir);
    AddVec3(out, *from, v);
}

// Resets the supplied FunkyFov state in place and returns the same pointer.
FunkyFov* InitFunkyFov(FunkyFov* p) {
    ResetFunkyFov(p);
    return p;
}

// Clears acc and last, sets target to gMaxFunkyFov and sets t to 1.0f.
void ResetFunkyFov(FunkyFov* f) {
    f->acc = 0;
    f->last = 0;
    f->target = gMaxFunkyFov;
    f->t = 1.0f;
}

extern f32 gFunkyFovScale;  // funky fov scale
extern s32 gFunkyFovEaseStart;  // funky fov ease start time
extern s32 gFunkyFovEaseEnd;  // funky fov ease end time

// Restarts the funky-FOV zoom when fresh (target gFunkyFovScale * fov, at most gMaxFunkyFov); unless paused, t then
// eases 0 to 1 over gFunkyFovEaseStart..gFunkyFovEaseEnd of the time since. physcam blends target to fov by t (TV
// cameras only: unused, see top).
void UpdateFunkyFov(FunkyFov* f, s32 now, int paused, int fresh, f32 fov) {
    if (fresh) {
        f->last = now;
        f->acc = 0;
        f->target = MinF(gFunkyFovScale * fov, gMaxFunkyFov);
    }
    if (paused) {
        f->last = now;
        return;
    }
    f->acc += now - f->last;
    f->last = now;
    f->t = Ease(LerpRange(gFunkyFovEaseStart, gFunkyFovEaseEnd, 0.0f, 1.0f, f->acc));
}

extern f32 gEasedPositionGap;

// out = from + dir * (distance to `to`, eased by f->t). TV cameras only (unused, see top).
void CalculateEasedPosition(FunkyFov* f, ValVec3* out, const ValVec3* from, const ValVec3* dir, const ValVec3* to) {
    f32 d = PSVECDistance(from, to) - gEasedPositionGap;
    f32 k = f->t;
    f32 t = Lerp(0.0f, d, k);
    AddScaledVec3(out, *from, *dir, t);
}

extern f32 gPassByRangeSq;  // pass-by range squared
extern u8 gShakeCamPosition;   // 1 adds position jitter to the pass-by rumble; nothing sets it, so 0
extern u8 gShakeCamRotation;   // shake rotation
extern f32 gCamTrackLookahead;  // track distance ahead of the camera
extern f32 gCamShakeMinSpeed;  // slowest speed that shakes
extern f32 gCamShakeFullSpeed;  // speed for full shake
extern f32 gCamShakePosScale;  // position shake
extern f32 gCamShakeRotScale;  // rotation shake

// TV camera rumble (unused, see top): find the car about to pass the camera (just ahead of it along the track and
// nearest in space) and shake the camera's position and orientation by its speed and closeness.
void UpdateCameraRumble(CamLink* link, int paused, ValMatrix* pose, const ValVec3* eye, CarBody* car) {
    if (paused) {
        return;
    }
    const ValVec3* car_pos;
    IdealFollower* trk = car->src->Ideal();  // CarBody::src (0x270): the car's DeityCar
    V2C xz(pose->pos.x, pose->pos.z);
    const ILPos& at = LocateOnRacingLine(trk, &xz);
    f32 camDist = gCamTrackLookahead + at.Dist();
    int n = GetCamPlayerCount();
    f32 best = gPassByRangeSq;
    CarBody* near = 0;
    for (int i = 0; i < n; i++) {
        CarBody* other_car = GetDeityCarByIndex(i)->Car();
        car_pos = &other_car->mtx.pos;
        V2C rxz(car_pos->x, car_pos->z);
        const ILPos& rat = LocateOnRacingLine(trk, &rxz);
        f32 d = rat.Dist() - camDist;
        if (d < 0.0f) {
            u32 lap = trk->il.seg ? trk->il.seg->type : 3;
            d += trk->line->len[lap];
        }
        if (Sq(d) < gPassByRangeSq) {
            f32 sq = PSVECSquareDistance(eye, car_pos);
            if (sq < best) {
                best = sq;
                near = other_car;
            }
        }
    }
    if (near) {
        f32 a = InvLerp(gCamShakeMinSpeed, gCamShakeFullSpeed, near->driven_wheel_speed);
        f32 ka = LerpClamped(0.0f, 1.0f, a);
        f32 b = InvLerp(gPassByRangeSq, 0.0f, best);
        f32 k = ka * LerpClamped(0.0f, 1.0f, b);
        f32 move = gCamShakePosScale * k;
        f32 turn = gCamShakeRotScale * k;
        if (gShakeCamPosition) {
            RVec3 j(GetRandomFloatInRange(6, -move, move), GetRandomFloatInRange(6, -move, move),
                    GetRandomFloatInRange(6, -move, move));
            AddVec3(&pose->pos, pose->pos, j);
        }
        if (gShakeCamRotation) {
            RVec3 w(GetRandomFloatInRange(6, -turn, turn), GetRandomFloatInRange(6, -turn, turn),
                    GetRandomFloatInRange(6, -turn, turn));
            Mat3 rot;
            SetRotVec(&rot, w);
            Mat3Mul(&pose->rot, &pose->rot, &rot);
        }
    }
}

// The R_FIXED TV camera: posed by a rotation vector, with the same pass-by rumble as UpdateCameraRumble. Never reached:
// TvCamera::Load turns R_FIXED into FIXED plus kTvCamRumble, so physcam's kTvCamRFixed case never runs.
void UpdateRumbleFixedTvCamera(CamRec* c, const ValVec3& w, const ValVec3* eye, f32 fov) {
    UpdateCameraPose(c, w, fov);
    if (IsPhysicsPaused()) {
        return;
    }
    const ValVec3* car_pos;
    IdealFollower* trk = c->car->src->Ideal();
    V2C xz(c->pose.pos.x, c->pose.pos.z);
    const ILPos& at = LocateOnRacingLine(trk, &xz);
    f32 camDist = gCamTrackLookahead + at.Dist();
    int n = GetCamPlayerCount();
    f32 best = gPassByRangeSq;
    CarBody* near = 0;
    for (int i = 0; i < n; i++) {
        CarBody* car = GetDeityCarByIndex(i)->Car();
        car_pos = &car->mtx.pos;
        V2C rxz(car_pos->x, car_pos->z);
        const ILPos& rat = LocateOnRacingLine(trk, &rxz);
        f32 d = rat.Dist() - camDist;
        if (d < 0.0f) {
            u32 lap = trk->il.seg ? trk->il.seg->type : 3;
            d += trk->line->len[lap];
        }
        if (Sq(d) < gPassByRangeSq) {
            f32 sq = PSVECSquareDistance(eye, car_pos);
            if (sq < best) {
                best = sq;
                near = car;
            }
        }
    }
    if (near) {
        f32 a = InvLerp(gCamShakeMinSpeed, gCamShakeFullSpeed, near->driven_wheel_speed);
        f32 ka = LerpClamped(0.0f, 1.0f, a);
        f32 b = InvLerp(gPassByRangeSq, 0.0f, best);
        f32 k = ka * LerpClamped(0.0f, 1.0f, b);
        f32 move = gCamShakePosScale * k;
        f32 turn = gCamShakeRotScale * k;
        if (gShakeCamPosition) {
            RVec3 j(GetRandomFloatInRange(6, -move, move), GetRandomFloatInRange(6, -move, move),
                    GetRandomFloatInRange(6, -move, move));
            AddVec3(&c->pose.pos, c->pose.pos, j);
        }
        if (gShakeCamRotation) {
            RVec3 w(GetRandomFloatInRange(6, -turn, turn), GetRandomFloatInRange(6, -turn, turn),
                    GetRandomFloatInRange(6, -turn, turn));
            Mat3 rot;
            SetRotVec(&rot, w);
            Mat3Mul(&c->pose.rot, &c->pose.rot, &rot);
        }
    }
}

// Gives view idx its part of the screen: all of it alone, else two columns of (views + 1) / 2 rows, filled down
// each column first (UpdateCameraTracking calls it).
void SetSplitScreenView(CamView* p, int idx) {
    int n = GetPhysViewCount();
    int cols = (n > 1) + 1;
    int rows = (n + cols - 1) / cols;
    int w = gScreenWidth / cols;
    int h = gScreenHeight / rows;
    p->w = w;
    p->h = h;
    p->x = w * (idx / rows);
    p->y = h * (idx % rows);
}

// UpdateCameraTracking clamps the near plane from 3 to 0.5 over 22.5 to 67.5
// degrees of FOV. The far plane scales to 80% unless there is one physics view.
void SetViewClipPlanes(CamView* p) {
    f32 t = InvLerp(DegToRad(22.5f), DegToRad(67.5f), p->fov);
    f32 c = Clamp01(t);
    f32 k = -2.5f;
    p->nearZ = 3.0f + c * k;
    p->farZ = gCameraFarPlane * (GetPhysViewCount() == 1 ? 1.0f : 0.8f);
}

// Keeps the near plane above the ground: raises the view by its deepest corner (not for blimp 0x11 or held pose 0x15).
void AdjustCameraNearPlane(CamView* p) {
    ValVec3 near_corner;
    ValVec3 world_corner;
    f32 nearZ = p->nearZ;
    f32 s = nearZ * p->tanHalf;
    f32 hx = s / gWidescreenScale;
    f32 hy = (p->h * s) / p->w;
    f32 lift = 0.0f;
    for (int i = 0; i < 4; i++) {
        f32 cx = (i & 1) ? hx : -hx;
        f32 cy = (i & 2) ? hy : -hy;
        near_corner.x = cx;
        near_corner.y = cy;
        near_corner.z = nearZ;
        MulVecM(&world_corner, &near_corner, &p->pose.rot);
        AddVec3(&world_corner, world_corner, p->pose.pos);
        f32 d = GetGroundHeightNoHint(world_corner.x, world_corner.z) - world_corner.y;
        lift = MaxF(lift, d);
    }
    if (p->modeB != kCamBlimp && p->modeB != kCamSavedPose) {
        p->pose.pos.y = p->pose.pos.y + lift;
    }
}

void InitFixedCameraFrame(void);
void InitTracksideCameraFrame(void);
int HandleCameraZoomEvent(const void* event_data);

// Camera manager start-up: initialises the four camera records, the named/fixed cameras, the crash
// volume handle and the cheer sound, then resets. Every record starts in mode 0xA. InitializeRacePhysics passes
// the view count; nothing here reads it.
void InitializeCameraManager(int nViews) {
    GetPhysicsRaceOpts();
    CamRec* c = gCameraRecords;
    for (int i = 0; i < kWorldViewSlots; i++) {
        memset(c, 0, sizeof(CamRec));
        c->view_index = i;
        c->zoomTime = 0.0f;
        c->blendTime = 0.0f;
        c->nextTarget = 0;
        c->target = 0;
        c->nextMode = kCamOverhead;
        c->mode = kCamOverhead;
        c->smoothed_up.x = 0.0f;
        c->smoothed_up.y = 1.0f;
        c->smoothed_up.z = 0.0f;
        c->smoothed_bounce.x = 0.0f;
        c->smoothed_bounce.y = 0.0f;
        c->smoothed_bounce.z = 0.0f;
        c->reset = 1;
        c->pose.Identity();
        c->lastPose = c->pose;
        c->vel.x = 0.0f;
        c->vel.y = 0.0f;
        c->vel.z = 0.0f;
        c->carVel.x = 0.0f;
        c->carVel.y = 0.0f;
        c->carVel.z = 0.0f;
        c->trailPose.Identity();
        c->carFrame.Identity();
        c->car = 0;
        c->lastCar = 0;
        c->prevMode = kCamOverhead;
        c->w1C = 10;
        c->saved.Identity();
        c->saved_fov = DegToRad(67.5f);
        c++;
    }
    ClearNamedCamTransitions();
    InitFixedCameraFrame();
    InitTracksideCameraFrame();
    InitializeScriptNodeVariables();
    InitCamCycles();
    ResetCameraHeightParameters();
    gCrashVolumeHandle = AllocateVolumeHandle("crash_vol");
    gCameraCheerSound = CreateSound2D("cheer3.sfx", kSndClassUi);
    RegisterEventHandler(HandleCameraZoomEvent, kPhysMsgJumpBoost);
    ResetCameraManager();
}

void ResetCameraMountSelection(s32 mount_index);
extern f32 gCrashCameraStartTime;

// Resets the four camera records, the TV camera, the crash state and volume, the shake table, the mount selection, the
// height tracking and the zoom timers.
void ResetCameraManager(void) {
    ResetTvCamera();
    CamRec* c = gCameraRecords;
    for (int i = 0; i < kWorldViewSlots; i++) {
        c->zoomTime = 0.0f;
        c->blendTime = 0.0f;
        c->lastCar = 0;
        c->lastFrame = -1;
        c->reset = 1;
        c->carReset = 1;
        c->speedFrac = 0.0f;
        c->eye.x = 0.0f;
        c->eye.y = 0.0f;
        c->eye.z = 0.0f;
        c->smoothed_up.x = 0.0f;
        c->smoothed_up.y = 1.0f;
        c->smoothed_up.z = 0.0f;
        c->tvCameraIndex = 0;
        c->lastFov = DegToRad(67.5f);
        ResetCamShake(&c->shakeState);
        ResetFunkyFov(&c->funkyFov);
        c->shakeStartTime = -100.0f;
        c->orbitAngle = i;
        c->headingEase = 0.0f;
        c->view_direction_state = 0.0f;
        c->region_index = -1;
        c->last_region_index = -1;
        if (!IsPhysicsFrozen()) {
            ValMatrix id;
            id.rot.Identity();
            id.pos.Set(0.0f, 0.0f, 0.0f);
            GetCurrentNamedCamPose(&c->saved, &c->saved_fov);
        }
        ResetGroundHint(&c->camGroundHint);
        c->prev.pose.rot.Identity();
        c->prev.pose.pos.Set(0.0f, 0.0f, 0.0f);
        c->prev.fov = DegToRad(90.0f);
        c->prev.start = -1000.0f;
        c++;
    }
    gCrashCameraActive = 0;
    gCrashCameraStartTime = -999.0f;
    SetVolumeClamped(gCrashVolumeHandle, 1.0f);
    InitializeShakeEntries();
    ResetCameraMountSelection(0);
    ResetCameraHeightTracking();
    f32* q = gCamZoomTimers;
    for (int i = 0; i < kRaceCarSlots; i++) {
        *q++ = 0.0f;
    }
}

// Camera-manager shutdown (CleanupRaceSession): removes the zoom-event handler, frees the camera script, ends the
// physics camera and frees the cheer sound and crash volume handle that InitializeCameraManager made.
void CleanupCameraManager(void) {
    EventUnInstallHandler(HandleCameraZoomEvent);
    FreeCameraScript();
    PhysCameraEnd();
    if (gCameraCheerSound) {
        delete gCameraCheerSound;
        gCameraCheerSound = 0;
    }
    FreeVolumeHandle(&gCrashVolumeHandle);
}

// Points into the current view's camera pose for sorting car tags and measuring their distance.
ValMatrix* GetCameraPose(int i) { return &GetCameraRecord(i)->pose; }

// Gives the script, return transition and track map access to the whole camera record for a view.
CamRec* GetCameraRec(int i) { return GetCameraRecord(i); }

void UpdateCameraMode(CamRec* c, u8* useCamGround, int idx);
void UpdateChaseCameraShake(CamRec* c, int idx);

// Modes 0-9 and 0xE (in-car, truck-mounted and chase views): the ones with car rumble and the hit wobble check. Only
// 4-6, 8 and 9 of them can show a wobble: UpdateCameraMode clears the shake in the others.
static inline bool IsChaseCamMode(int m) {
    return (m >= 0 && m < 10) || m == 0xE;
}

// The rumble UpdateCameraTracking puts in view->rumble: 0 while paused; the jump-camera blend (never: no jump_file);
// in modes 0-9 and 0xE, GetCarRumbleLevel(target), down to half as the camera's z axis turns off the car's; else 0.
static inline f32 CameraRumble(CamRec* c) {
    f32 rumble;
    if (!IsPhysicsPaused()) {
        if (GetJumpCamBlend(c->target, &rumble)) {
            return rumble;
        }
        if (IsChaseCamMode(c->mode)) {
            rumble = GetCarRumbleLevel(c->target);
            return rumble * LerpRange(0.97f, 0.87f, 1.0f, 0.5f,
                                      FAbs(PSVECDotProduct(&c->pose.rot.z, &c->carFrame.rot.z)));
        }
    }
    return 0.0f;
}

// Per-frame camera update for player idx: run the current camera type, blend from last frame's pose by the
// tick alpha, and fill the view (pose, fov, rumble, flags). The zoom timers count down unless paused.
void UpdateCameraTracking(CamView* view, int idx) {
    SetSplitScreenView(view, idx);
    if (ApplyInterludeCamera(view, idx)) {
        SetViewClipPlanes(view);
        return;
    }
    CamRec* c = GetCameraRecord(idx);
    c->focus_distance = -1.0f;
    SelectJumpCam(c->target, idx);
    if (gPhysicsFrame != c->lastFrame) {
        c->lastPose = c->pose;
        c->lastFrame = gPhysicsFrame;
    }
    if (c->nextMode < 0 || c->nextMode >= 0x22) {
        c->nextMode = 4;
    }
    view->modeA = c->w1C;
    gTvCamInCar = 0;
    c->target = c->nextTarget;
    c->mode = c->nextMode;
    c->fov = DegToRad(97.5f);
    c->car = GetRaceCarRec(c->target);
    ValVec3 pos;
    pos.Set(c->pose.pos);
    u8 useCamGround = 0;
    int flags;
    if (c->car) {
        UpdateCameraMode(c, &useCamGround, idx);
        flags = GetCamModeFlags(c->mode);
        if (c->car->look_back) {
            flags |= 0x20;
        }
    } else {
        flags = GetCamModeFlags(c->mode);
    }
    UpdateChaseCameraShake(c, idx);
    // Give the listener the current pose, then blend the view unless this is the blimp
    Listener listener = {c->target, &c->pose, &c->vel};
    SetSoundListener(listener, idx);
    if (c->mode != kCamBlimp) {
        const f32 alpha = gPhysicsTickAlpha;
        ValMatrix blend;
        LerpMtx(&blend, &c->lastPose, &c->pose, alpha);
        view->pose = blend;
    } else {
        view->pose = c->pose;
    }
    view->fov = c->fov;
    view->tanHalf = tan(0.5f * c->fov);
    view->rumble = CameraRumble(c);
    view->focus_distance = c->focus_distance;
    // Copy reset into the view flags and clear both reset fields
    if (c->reset) {
        flags |= 0x10;
    }
    c->reset = 0;
    c->carReset = 0;
    view->modeB = c->mode;
    view->car = c->target;
    view->flags = flags;
    if (useCamGround) {
        view->carId = c->camGroundHint;
    } else {
        view->carId = c->car->hint[0];
    }
    if (!IsPhysicsPaused()) {
        for (int i = 0; i < kRaceCarSlots; i++) {
            f32 v = gCamZoomTimers[i] - kFrameTime;
            gCamZoomTimers[i] = (0.0f > v) ? 0.0f : v;
        }
    }
    SetViewClipPlanes(view);
    AdjustCameraNearPlane(view);
}

// CameraShake_ASE::Update requests a shake for each car passing its bound test. The first matching camera
// where strength exceeds shake_strength * (1 - (now - shakeStartTime) / 0.5) takes the shake. The threshold
// is not clamped at zero.
void SetCameraShake(CarBody* car, f32 strength) {
    f32 now = gPhysicsTime;
    for (int i = 0; i < kWorldViewSlots; i++) {
        CamRec* c = GetCameraRecord(i);
        if (c->car == car && strength > c->shake_strength * (1.0f - (now - c->shakeStartTime) / 0.5f)) {
            c->shakeStartTime = now;
            c->shake_strength = strength;
            return;
        }
    }
}

// Gets the camera flags for the current mode. Tracking adds mask 0x20 if the target car is looking back.
int GetCamModeFlags(int mode) { return GetCameraModeFlags(mode); }

// Selects a live camera slot by view index, with no bounds check or copy.
CamRec* GetCameraRecord(int i) { return &gCameraRecords[i]; }
extern f32 gCrashCameraStartTime;

// Unused: gCrashCameraActive is only ever cleared (see top). The effect would orbit once in three seconds while
// fading crash and cheer volumes in opposite directions. On expiry it always restores crash volume. It resumes
// physics only if the escape menu is closed.
void HandleCrashCameraEffect(CamRec* c) {
    f32 t = 0.001f * GetMilliseconds() - gCrashCameraStartTime;
    if (t > 3.0f) {
        gCrashCameraActive = 0;
        gCrashCameraStartTime = -999.0f;
        SetVolumeClamped(gCrashVolumeHandle, 1.0f);
        if (!IsEscapeMenuActive()) {
            ResumePhysics();
        }
        return;
    }
    f32 vol;
    f32 ang;
    f32 u = t / 3.0f;
    vol = 0.0f;
    if (t < 0.5f) {
        f32 fadeIn = t / 0.5f;
        vol = Lerp(1.0f, 0.0f, fadeIn);
    } else if (t > 2.5f) {
        f32 fadeOut = InvLerp(2.5f, 3.0f, t);
        vol = Lerp(0.0f, 1.0f, fadeOut);
    }
    SetVolumeClamped(gCrashVolumeHandle, vol);
    gCameraCheerSound->SetVolume(1.0f - vol);
    f32 ease = Ease(u);
    ang = DegToRad(Lerp(0.0f, 360.0f, ease));
    ValMatrix cam;
    ValMatrix car;
    cam = c->pose;
    car = c->carFrame;
    f32 dist = PSVECDistance(&car.pos, &cam.pos);
    ValMatrix f;
    f = cam;
    f.pos.AddScaled(f.rot.z, dist);
    ValVec3 euler;
    euler.x = 0.0f;
    euler.y = ang;
    euler.z = 0.0f;
    TurnOuter(&f.rot, euler);
    f32 back = -dist;
    f.pos.AddScaled(f.rot.z, back);
    c->pose = f;
}

// Mode 0x12 (unused: never set, see top): the free camera pose on the car frame, with the camera FOV. Reset makes
// the free pose identity first.
void ApplyFreeCamPose(CamRec* c) {
    if (c->reset) {
        gFreeCamPose.Identity();
    }
    MulRigidMtx(&c->pose, gFreeCamPose, &c->carFrame);
    c->fov = gCameraFov;
}

extern f32 gCamMountBlendTime;  // blend time for the eye, up and fov (ka)
extern f32 gCamMountPosBlendTime;  // blend time for the aim point (kb)

// A mount: aim point and eye in the frame at racing line 0's first point, field of view, and whether the blend is
// eased.
struct CamMount {
    // Unused. Physics flag 0x100 stays clear. The ideal-line camera would transform this local aim at line 0.
    f32 aim[3];  // offset 0x0
    // Unused. Physics flag 0x100 stays clear. The ideal-line camera would transform this local eye at line 0.
    f32 eye[3];  // offset 0xC
    f32 fov;     // offset 0x18
    // Unused. Physics flag 0x100 stays clear and both mount indices stay zero. Only the source selects easing.
    u8 eased;    // offset 0x1C
};

f32 gCameraFov = DegToRad(kDefaultFovDeg);  // default field of view
u8 gTvCamInCar;
f32 gCameraFarPlane;
u8 gCrashCameraActive;
f32 gCrashCameraStartTime;
GameSound* gCameraCheerSound;
VolumeHandle* gCrashVolumeHandle;
u8 gShakeCamPosition;
ValMatrix gFreeCamPose;
CamRec gCameraRecords[kWorldViewSlots];
ValMatrix gFixedCameraFrame;
ValMatrix gTracksideCamFrame;  // trackside camera frames
f32 gCamZoomTimers[kRaceCarSlots];
ShakeEntry gCamShakeTable[100];
s32 gPendingCameraOffsets[kWorldViewSlots];
f32 gPassByRangeSq = Sq(30.0f);
s32 gCamMountFrom;
s32 gCamMountTo;
s16 gCamGroundHint[kWorldViewSlots];
const CamMount gCamMounts[3] = {
    {{0.0f, 0.7f, 0.0f}, {0.0f, 0.8f, 9.0f}, DegToRad(42.5f), 1},
    {{0.0f, -0.5f, -30.5f}, {0.0f, 2.1f, 1.0f}, DegToRad(55.0f), 1},
    {{0.1f, 1.1f, -0.2f}, {-9.5f, 2.5f, 4.2f}, DegToRad(60.0f), 0},
};

// Mount camera points averaged over the ideal-line frames: the aim point and eye in the frame, and its up vector.
struct MountView {
    // Unused. Without physics flag 0x100 the ideal-line camera never computes this world-space aim.
    ValVec3 aim; // offset 0x0
    // Unused. Without physics flag 0x100 the ideal-line camera never computes this world-space eye.
    ValVec3 eye; // offset 0xC
    // Unused. The ideal-line camera would average two frame y axes. Physics flag 0x100 stays clear.
    ValVec3 up;  // offset 0x18
};

// Unused: mode 0x18 is never set, and it would need physics flag 0x100 (see top). Mount camera at the first point of
// racing line 0 (a fresh IdealFollower): both points of the From and To mounts in that frame, blended over time. The
// frame is an average of two samples taken at the same point, so it is that one frame. From and To are always mount
// 0 (ResetCameraMountSelection(0)) and mount.start stays 0, so nothing would blend: it would hold mount 0.

void UpdateIdealLineCamera(CamRec* c) {
    RVec3 m[2][2] = {
        RVec3(gCamMounts[gCamMountFrom].aim[0], gCamMounts[gCamMountFrom].aim[1], gCamMounts[gCamMountFrom].aim[2]),
        RVec3(gCamMounts[gCamMountFrom].eye[0], gCamMounts[gCamMountFrom].eye[1], gCamMounts[gCamMountFrom].eye[2]),
        RVec3(gCamMounts[gCamMountTo].aim[0], gCamMounts[gCamMountTo].aim[1], gCamMounts[gCamMountTo].aim[2]),
        RVec3(gCamMounts[gCamMountTo].eye[0], gCamMounts[gCamMountTo].eye[1], gCamMounts[gCamMountTo].eye[2])};
    MountView out[2];
    f32 t;
    f32 half = 0.5f;
    // Build the averaged aim point, eye and up vector for the source and target mounts.
    for (int i = 0; i < 2; i++) {
        int j;
        int k;
        MountView* o = &out[i];
        o->aim.x = 0.0f;
        o->aim.y = 0.0f;
        o->aim.z = 0.0f;
        o->eye.x = 0.0f;
        o->eye.y = 0.0f;
        o->eye.z = 0.0f;
        o->up.x = 0.0f;
        o->up.y = 0.0f;
        o->up.z = 0.0f;
        ValMatrix fr[2];
        for (j = 0; j < 2; j++) {
            s32 hit;
            ValMatrix* r;
            IdealFollower f(0, 0);
            V2 xz;
            f.il.Pos(&xz);
            ValVec3 v;
            FromGround(&v, &xz);
            ValVec3 n;
            hit = 0;
            GetGroundAt(gCamGroundHint, &v, &n, &hit);
            r = &fr[j];
            r->rot.z.Set(f.dir.x, 0.0f, f.dir.y);
            PSVECNormalize(&r->rot.z, &r->rot.z);
            PSVECCrossProduct(&n, &r->rot.z, &r->rot.x);
            PSVECNormalize(&r->rot.x, &r->rot.x);
            PSVECCrossProduct(&r->rot.z, &r->rot.x, &r->rot.y);
            PSVECNormalize(&r->rot.y, &r->rot.y);
            r->pos = v;
        }
        RVec3 in = m[i][0];
        for (k = 0; k < 2; k++) {
            ValVec3 res;
            MulVecM(&res, &in, &fr[k].rot);
            AddVec3(&res, res, fr[k].pos);
            o->aim.AddScaled(res, half);
        }
        RVec3 in2 = m[i][1];
        for (k = 0; k < 2; k++) {
            ValVec3 res2;
            MulVecM(&res2, &in2, &fr[k].rot);
            AddVec3(&res2, res2, fr[k].pos);
            o->eye.AddScaled(res2, half);
        }
        for (k = 0; k < 2; k++) {
            f32* d = &o->up.x;
            const f32* v = &fr[k].rot.y.x;
            for (int n = 0; n < 3; n++) {
                *d++ += *v++ * half;
            }
        }
    }
    // Interpolate camera position, target, up vector, and FOV between the two mounts.
    t = gPhysicsTime - c->mount.start;
    f32 ka;
    ka = gCamMounts[gCamMountFrom].eased ? Ease(t / gCamMountBlendTime) : t / gCamMountBlendTime;
    f32 kb;
    kb = gCamMounts[gCamMountFrom].eased ? Ease(t / gCamMountPosBlendTime) : t / gCamMountPosBlendTime;
    MountView* o0 = &out[0];
    MountView* o1 = &out[1];
    RVec3 bl(Lerp(o0->eye.x, o1->eye.x, ka), Lerp(o0->eye.y, o1->eye.y, ka), Lerp(o0->eye.z, o1->eye.z, ka));
    RVec3 al(Lerp(o0->aim.x, o1->aim.x, kb), Lerp(o0->aim.y, o1->aim.y, kb), Lerp(o0->aim.z, o1->aim.z, kb));
    RVec3 up(Lerp(o0->up.x, o1->up.x, ka), Lerp(o0->up.y, o1->up.y, ka), Lerp(o0->up.z, o1->up.z, ka));
    PSVECNormalize(&up, &up);
    c->fov = Lerp(gCamMounts[gCamMountFrom].fov, gCamMounts[gCamMountTo].fov, ka);
    AimCamera(bl, al, c, up);
}

// Sets both camera blend endpoints to the same mount and resets the ground hint.
void ResetCameraMountSelection(s32 mount_index) {
    gCamMountFrom = mount_index;
    gCamMountTo = mount_index;
    ResetGroundHint(gCamGroundHint);
}

// Allows push shake in camera modes 4, 5, 6, 8, 9 and 23 (0x17). 0x17 only arms it: the wobble shows in IsChaseCamMode
// modes, not 0x17.
int IsPushShakeCamMode(int mode) {
    return mode == 4 || mode == 5 || mode == 6 || mode == 8 || mode == kCamChaseView || mode == 23;
}

// Runs but does nothing: race setup builds the fixed and trackside camera views, but the game never selects either.
// Take 30% of the segment width, then subtract 0.305 m. From the given point on the centre line, move that far
// to the right as you face along the line. Set the camera 2 m above the ground there. If the ground check fails,
// the game uses zero for ground height and still adds 2 m.
// Turn the direction of that sideways move by the given angle in radians to get the camera's forward direction.
// For each view, the camera matrix lists right, up and forward in three rows, followed by the camera position.
void BuildFixedCameraFrame(ValMatrix* rec, const IdealPoint* seg, f32 t, f32 angle) {
    f32 inv;
    const IdealPoint* next;
    next = seg->next;
    f32 sn;
    V2 pos;
    V2 d;
    V2 pt;
    pos.x = Lerp(seg->pos.x, next->pos.x, t);
    pos.y = Lerp(seg->pos.y, next->pos.y, t);
    d.x = Lerp(seg->dir.x, next->dir.x, t);
    d.y = Lerp(seg->dir.y, next->dir.y, t);
    inv = 1.0f / (f32)sqrt(Len2(d.x, d.y));
    f32 px;
    f32 c;
    f32 off;
    const f32 x = d.x * inv;
    d.x = d.y * inv;
    d.y = -x;
    off = 0.3f * seg->width - 0.305f;
    pt.x = pos.x + d.x * off;
    pt.y = pos.y + d.y * off;
    rec->pos.y = 0.0f;
    rec->pos.x = pt.x;
    rec->pos.z = pt.y;
    SnapToGround(&rec->pos);
    px = d.x;
    rec->pos.y += 2.0f;
    c = (f32)cos(angle);
    sn = (f32)sin(angle);
    d.x = d.x * c - d.y * sn;
    d.y = px * sn + d.y * c;
    rec->rot.y.x = 0.0f;
    rec->rot.y.y = 1.0f;
    rec->rot.y.z = 0.0f;
    FromGround(&rec->rot.z, &d);
    PSVECCrossProduct(&rec->rot.y, &rec->rot.z, &rec->rot.x);
}

// Offsets from the first ideal point at t = 0, snaps to ground and raises the camera by 2. Uses angle 2.088. Built
// at start-up, shown only by mode 0x13, which nothing sets.
void InitFixedCameraFrame(void) {
    IdealFollower f(0, 0);
    BuildFixedCameraFrame(&gFixedCameraFrame, f.line->Points(), 0.0f, 2.088f);
}

// Runs but does nothing: race setup positions the trackside camera, but the game never selects that view (mode 0x14).
// For this camera the green flag reference point is halfway around the centre line. The game measures back along
// the line by four seconds of travel at grid speed. That is about 53.3 metres in Tutorial (30 mph) and 35.6 metres
// elsewhere (20 mph). The sideways distance from that point is 0.305 metres less than 30% of the segment width.
void InitTracksideCameraFrame(void) {
    IdealFollower f(0, 0);
    // The negative lead time tells the game to use four seconds for this camera.
    // Unused: if the search along the centre line found no segment, the game would ask for the line's first point.
    ILPos pos = f.convert_meters_to_ilpos(GetGridStartLongitude(-1.0f));
    if (!pos.seg) {
        pos.seg = f.line->Points();
    }
    BuildFixedCameraFrame(&gTracksideCamFrame, pos.seg, pos.t, 4.176f);
}

// Hit shake for chase cameras: for half a second after a bump the camera wobbles about all three axes
// (a sine wave per axis plus jitter), easing out with the time since the hit.
void UpdateChaseCameraShake(CamRec* c, int idx) {
    f32 t, amp, cycles;
    if (!IsCameraRacerSlotActive(idx) && !IsPhysicsPaused()) {
        if (IsChaseCamMode(c->mode)) {
            t = gPhysicsTime - c->shakeStartTime;
            if (t < 0.5f) {
                amp = c->shake_strength * Ease((0.5f - t) / 0.5f);
                if (amp > 0.05f) {
                    cycles = 9.0f;
                    // Each axis: jitter plus a sine wave, the three waves at slightly different rates.
                    RVec3 w(amp * (GetRandomFloatInRange(0, -DegToRad(3.0f), DegToRad(3.0f)) +
                                   sinf(2.0f * M_PI * t * cycles) * DegToRad(7.0f)),
                            amp * (GetRandomFloatInRange(0, -DegToRad(3.0f), DegToRad(3.0f)) +
                                   sinf(0.8f * (2.0f * M_PI * t) * cycles) * DegToRad(7.0f)),
                            amp * (GetRandomFloatInRange(0, -DegToRad(3.0f), DegToRad(3.0f)) +
                                   sinf(1.2f * (2.0f * M_PI * t) * cycles) * DegToRad(7.0f)));
                    Mat3 rot;
                    SetRotVec(&rot, w);
                    Mat3Mul(&c->pose.rot, &c->pose.rot, &rot);
                }
            }
        }
    }
}

int IsPushShakeCamMode(int mode);
void ApplyFreeCamPose(CamRec* c);
void UpdateIdealLineCamera(CamRec* c);
extern f32 gCameraPushShakeGain;

// The speed fraction (CamRec::speedFrac) for a car speed: 0.03 per unit, capped at 1.
static inline f32 SpeedFracForSpeed(f32 speed) {
    f32 r = 0.3f * 0.1f * speed;
    return MinF(1.0f, r);
}

// Runs camera mode c->mode for one frame: takes the car's frame, flags cuts (a mode change other than between 4 and
// kCamAnimation, or a new car), smooths speedFrac, lets the crash orbit take over, else switches on the mode; then arms
// the hit wobble from CarBody::push (modes 4-6, 8, 9, 0x17; in others and on a cut, clears it). *useCamGround picks
// which ground hint goes into the view's carId, which nothing reads. A cut (reset; view flag 0x10: rain and sparks
// skip that frame's motion streaks) need not jump: a chase mode eases 0.625 s from a previous 4-6, 8 or 0x17, else,
// or for a new or placed truck, it looks in from 20 m behind and 10 m above it (7: below) at its usual distance; 0x20
// eases from the chase view over 2 s; the crash orbit (from its second frame), mounts 0xC-0xE and tips camera jump.
void UpdateCameraMode(CamRec* c, u8* useCamGround, int idx) {
    CarBody* car = c->car;
    const ValVec3* off = &car->offset;
    c->carFrame = car->mtx;
    c->carVel.x = car->vel.x;
    c->carVel.y = car->vel.y;
    c->carVel.z = car->vel.z;
    c->vel.x = c->carVel.x;
    c->vel.y = c->carVel.y;
    c->vel.z = c->carVel.z;
    ValVec3 d;
    MulVecM(&d, off, &c->carFrame.rot);
    AddVec3(&c->carFrame.pos, c->carFrame.pos, d);
    // Detect mode or car switches, reset ground hints, and smooth the speed fraction.
    if (c->mode != c->prevMode && !(c->mode == 4 && c->prevMode == kCamAnimation) && !(c->prevMode == 4 && c->mode == kCamAnimation)) {
        c->reset = 1;
    }
    AdvanceCameraCycle(c);
    if (c->lastCar != c->car) {
        c->carReset = 1;
        c->lastCar = c->car;
        c->reset = 1;
    }
    if (c->reset) {
        ResetGroundHint(&c->camGroundHint);
    }
    c->eye.x = c->carFrame.pos.x;
    c->eye.y = c->carFrame.pos.y;
    c->eye.z = c->carFrame.pos.z;
    if (!IsPhysicsPaused()) {
        f32 r = SpeedFracForSpeed(c->car->speed);
        if (!c->reset && !c->carReset) {
            c->speedFrac = Lerp(c->speedFrac, r, 0.05f);
        } else {
            c->speedFrac = r;
        }
    }
    // Dispatch the active camera mode (crash orbit overrides the normal mode switch).
    if (!UpdateCrashOrbitCamera(c, idx)) {
        switch (c->mode) {
        case kCamCarPose:
            CalculateCameraPoseFromCar(c);
            break;
        case kCamCarMounted:
            UpdateCarMountedCamera(c);
            break;
        case kCamFrame:
            UpdateCameraFrame(c);
            break;
        case kCamFrameFromCar:
            UpdateCameraFrameFromCar(c);
            break;
        case kCamAnimation:
            InterpolateCameraAnimation(c);
            break;
        case 4:
        case 5:
        case 6:
        case kCamDown:
        case 8:
        case 0x17:
            UpdateChaseCameraUsingPreviousMode(c->mode, c);
            if (gCrashCameraActive) {
                HandleCrashCameraEffect(c);
            }
            break;
        case kCamChaseView:
            UpdateChaseCameraView(c);
            break;
        case kCamOverhead:
        case kCamOverhead2:
            UpdateOverheadCamera(c->mode, c);
            break;
        case kCamBlimp:
            UpdateBlimpCamera(c);
            *useCamGround = 1;
            break;
        case kCamFree:
            ApplyFreeCamPose(c);
            *useCamGround = 1;
            break;
        case kCamSavedPose:
        {
            RestoreSavedCameraPose(c);
            c->vel.x = 0.0f;
            c->vel.y = 0.0f;
            c->vel.z = 0.0f;
            *useCamGround = 1;
            break;
        }
        case kCamNamed:
            UpdateNamedCameraView(c);
            *useCamGround = 1;
            break;
        case kCamChaseFromPrevious:
            UpdateChaseCameraFromPreviousMode(c);
            break;
        case kCamIdealLine:
            if ((GetPhysicsFlags() >> 8) & 1) {
                UpdateIdealLineCamera(c);
            } else {
                UpdateCarMountedCamera(c);
            }
            break;
        case kCamTv:
            UpdateTvCameraMode(c->mode, c);
            *useCamGround = 1;
            break;
        case kCamLeft:
            camera_car(c, 1);
            break;
        case kCamRight:
            camera_car(c, 2);
            break;
        case kCamUp:
            camera_car(c, 3);
            break;
        case 0xF:
            camera_car(c, 4);
            break;
        case kCamFixed:
            c->pose = gFixedCameraFrame;
            break;
        case kCamTrackside:
            c->pose = gTracksideCamFrame;
            break;
        case kCamOrbit8:
            OrbitCameraAroundCar(c, 8.0f, 1.6f, 0.9f);
            break;
        case kCamFarOrbit:
        {
            f32 t = 0.0f;
            OrbitCameraAroundCar(c, Lerp(20.0f, 5.0f, t), Lerp(300.0f, 5.0f, t), Lerp(4.0f, 1.0f, t));
            break;
        }
        case 0x1B:
            UpdateChaseCameraUsingPreviousMode(kCamDown, c);
            break;
        case kCamOrbit9:
            OrbitCameraAroundCar(c, 9.0f, 2.6f, 0.9f);
            break;
        case 0x1D:
            UpdateChaseCameraUsingPreviousMode(kCamDown, c);
            break;
        case kCamNamedBlend:
            CalculateNamedCameraBlend(c, idx);
            break;
        default:
            GamePanic("Unrecognized camera type (%d) (id=%d)", c->mode, idx);
            break;
        }
    }
    PushScriptCamNode(c);
    c->prevMode = c->mode;
    c->lastFov = c->fov;
    // In the push-shake modes start a hit shake when the push beats the current one; in every other mode, or on a
    // reset, clear it.
    if (IsPushShakeCamMode(c->mode) && !c->reset && !c->carReset) {
        f32 w;
        f32 now = gPhysicsTime;
        f32 scale = 0.0014f * gCameraPushShakeGain;
        w = LerpRange(now, now - 0.25f, 0.0f, 1.0f, c->prev.start);
        f32 s = PSVECMag(&c->car->push);
        s *= scale;
        f32 maxShake = 0.25f;
        s = MinF(maxShake, s);
        f32 bump = w * s;
        f32 shakeStartTime = c->shakeStartTime;
        f32 e = Ease((0.5f - (now - shakeStartTime)) / 0.5f);
        f32 currentShake = c->shake_strength * e;
        if (bump > 0.04f && bump > currentShake) {
            c->shakeStartTime = now;
            c->shake_strength = bump;
        }
    } else {
        c->shakeStartTime = 0.0f;
        c->shake_strength = 0.0f;
    }
}


// Unused (only GetCamPose calls it, see top). Where camera type `type` would put player idx's camera right now: runs
// it on a copy of the record and returns the pose and fov, leaving the live camera alone.
void CalculateCameraPose(int idx, int type, ValMatrix* pose, f32* fov) {
    CamRec c = gCameraRecords[idx];
    c.prevMode = kCamSavedPose;
    c.mode = type;
    c.reset = 1;
    switch (type) {
    case kCamCarMounted:
        UpdateCarMountedCamera(&c);
        break;
    case kCamCarPose:
        CalculateCameraPoseFromCar(&c);
        break;
    case 4:
    case 5:
        UpdateChaseCameraUsingPreviousMode(type, &c);
        break;
    case kCamFrame:
        UpdateCameraFrame(&c);
        break;
    case kCamTv:
    case kCamBlimp:
        DebugPrint("Physcam: get_camera_frame: Unsupported camera to live transition to %d", type);
        break;
    }
    *pose = c.pose;
    *fov = c.fov;
}

// Queues the next mode for the given view and updates the cycle request only for view zero.
void SetCameraNextMode(s32 mode, int view_index, u8 cycle_request) {
    GetCameraRecord(view_index)->nextMode = mode;
    SetPrimaryCameraCycleRequest(view_index, cycle_request);
}

// Queues a car index for a view. Camera tracking copies it to the current target on the next update.
void SetCameraNextTarget(s32 target, int view_index) { GetCameraRecord(view_index)->nextTarget = target; }

// Returns the queued camera target offset for this slot and clears it to zero.
s32 TakePendingCameraOffset(int i) {
    s32 v = gPendingCameraOffsets[i];
    gPendingCameraOffsets[i] = 0;
    return v;
}

// Unused: only the debug replay's Page Down calls it (QueuePrevViewTarget), and no pad sends Page Down.
void QueuePrevCameraTarget(int i) { gPendingCameraOffsets[i] = -1; }

// Debug replay only (its Page Up, through QueueNextViewTarget), which only a 'T' still queued from the race opens
// (cscript.cpp IsScriptRecording). Sets the debug step to +1; in a normal replay Page Up restarts the replay.
void QueueNextCameraTarget(int i) { gPendingCameraOffsets[i] = 1; }

// Bounds the multiplayer replay car search by real car slots. The two TV rumble searches are unused.
int GetCamPlayerCount(void) { return GetRealCarSlotCount(); }

// Copies the pose and field of view into the selected view's saved camera state.
void SetSavedCameraPose(const ValMatrix* pose, int view_index, f32 fov) {
    CamRec* record = &gCameraRecords[view_index];
    record->saved = *pose;
    record->saved_fov = fov;
}

// Reads the car the view currently follows, even if a different target is queued.
u32 GetCameraTarget(int i) { return GetCameraRecord(i)->target; }

// Reads the active view mode for the tilt history check and the recording's single-view test.
s32 GetCameraMode(int i) { return GetCameraRecord(i)->mode; }

// Always false. The crash orbit never cancels on this flag.
int IsCrashCameraActive(void) { return gCrashCameraActive; }

// When a truck is placed (CarBody::SetState), the camera following it cuts: speedFrac from its speed, shake cleared,
// the old pose saved; the push wobble then fades in over 0.25 s.
void StartCameraTransition(CarBody* car) {
    for (int i = 0; i < kWorldViewSlots; i++) {
        CamRec* c = GetCameraRecord(i);
        if (c->car == car) {
            c->carReset = 1;
            c->reset = 1;
            c->speedFrac = SpeedFracForSpeed(c->car->speed);
            c->shake_strength = 0.0f;
            c->shakeStartTime = 0.0f;
            c->prev.pose = c->pose;
            c->prev.fov = c->fov;
            c->prev.start = gPhysicsTime;
            return;
        }
    }
}

// Unused transition helper. Every named transition supplies mode 0x22, skipping this pose and field-of-view update.
void GetCamPose(int idx, int type, ValMatrix* pose, f32* fov) { CalculateCameraPose(idx, type, pose, fov); }

// Copies the selected view's current camera pose and field of view to the two outputs.
void GetCameraPoseAndFov(int view_index, ValMatrix* out, f32* fov) {
    CamRec* record = &gCameraRecords[view_index];
    *out = record->pose;
    *fov = record->fov;
}

// Runs the return camera's mode on its saved record before the named blend checks for race end.
void UpdateCamMode(CamRec* c, u8* useCamGround, int idx) { UpdateCameraMode(c, useCamGround, idx); }

// The zoom timer of car i; 0 for an index out of range.
f32 GetCamZoomTimer(int i) {
    if (i >= 0 && i < sizeof(gCamZoomTimers) / sizeof(gCamZoomTimers[0])) {
        return gCamZoomTimers[i];
    }
    return 0.0f;
}

// Stores the race camera's 2250 far plane. Multiple physics views use 80 percent of that distance.
void SetCameraFarPlane(f32 farPlane) { gCameraFarPlane = farPlane; }

// A Turbo Jump (kPhysMsgJumpBoost) sets that car's zoom timer to 0.5 s (ignored out of range); returns 4. The timers
// count down once per view per frame, so it lasts half as long in Versus.
int HandleCameraZoomEvent(const void* event_data) {
    const s32* car_index = (const s32*)event_data;
    s32 i = *car_index;
    if (i >= 0 && i < sizeof(gCamZoomTimers) / sizeof(gCamZoomTimers[0])) {
        gCamZoomTimers[i] = 0.5f;
    }
    return 4;
}

f32 gCameraPushShakeGain = 0.65f;
s32 gFunkyFovEaseStart = 1000;
s32 gFunkyFovEaseEnd = 2500;
f32 gFunkyFovScale = 3.0f;
f32 gMaxFunkyFov = 130.0f;
f32 gEasedPositionGap = 30.0f;
u8 gShakeCamRotation = 1;
f32 gCamTrackLookahead = 10.0f;
f32 gCamShakeMinSpeed = 45.0f;
f32 gCamShakeFullSpeed = 46.0f;
f32 gCamShakePosScale = 0.02f;
f32 gCamShakeRotScale = 0.002f;
f32 gCamShakeMaxX = 12.0f;
f32 gCamShakeMaxY = 4.0f;
s32 gCamShakeMinTime = 500;
s32 gCamShakeMaxTime = 1500;
f32 gCamMountBlendTime = 4.0f;
f32 gCamMountPosBlendTime = 4.0f;
