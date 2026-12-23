// Car models: the drawable car bound to a racer's physics state -
// LOD models from "<car>.car/lod.val" (with mirror/shadow LODs and per-LOD wheel/rider flags), bone
// surfaces, the xray efx mesh, the four wheels and the cockpit gauges (speedometer, tachometer, oil,
// water, fuel, volt needles and the speedo slider). Car 0 draws every car each pass, the player's own
// car last. Names are guesses apart from the strings.
// DrawCarModels draws all eight.
// Talks to: animobj (base), wheelmod, drivmod, model, mrender, world, stuntpart.
#include "game/shadowvol.h"
#include "game/bonemgr.h"
#include "game/raceopts.h"
#include "game/stuntpart.h"
#include "game/phystask.h"
#include "game/carinfo.h"
#include "game/vec3_inl.h"

struct CarDef;
struct CarDrawState;
#include "game/ground.h"
#include "game/wheelmod.h"
#include "game/mem.h"
#include <revolution/MTX/vec.h>
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/options.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/joint.h"
#include "game/res.h"
#include "game/world.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/sunelev.h"
#include "game/halfblack.h"
#include "game/xraysusp.h"
#include "game/cardrawwheel.h"
#include "game/modelinfo.h"
#include "game/carmodel.h"
#include "game/racer.h"
#include "game/animobj.h"
#include "game/racesetup.h"
#include "game/gamedb.h"
#include "game/units.h"
#include <revolution/MTX/mtxtypes.h>  // Vec
#include "game/strcopy.h"
#include <math.h>

#include "game/animslot.h"
#include "game/carbody.h"
#include "game/mathutil.h"

// The racer description the model is built for.
#include "game/carres.h"
#include "game/strcat.h"
#include "game/vecmul.h"
#include "game/eventtype.h"
#include "game/trigf.h"

struct Joint;

// The car lighting colours (two packed colours and an alpha). Name unproven.
struct CarTint {
    u32 c0;     // offset 0x0
    u32 c1;     // offset 0x4
    f32 alpha;  // offset 0x8
};

struct BoneArg {
    s32 a;
    s32 b;
};

extern "C" {

  // carinfo.cpp
DriverModel* CreateDriverModel(const char* name, s32 model, s32 inst);
void FreeDriverModel(DriverModel* p);
void DrawDriverModel(DriverModel* d, const CarDrawState* car, int show);
struct BoneCmd;
BoneCmd* mrCreateBoneVectorCommand(int start, const ValVec3* bone_vectors, int n);
BoneCmd* mrCreateBoneVectorWordCommand(int start, const ValVec3* bone_vectors, int n, int wstart, const u32* words,
                                       int word_count);
}

extern u8 gSkipLeftoverMaskedDraw;

CarModel* gCarModels[kRaceCarSlots];
CarTint gCarLighting;

extern const f32 WheelTurnAngle;
extern const f32 gWheelTurnScale = WheelTurnAngle;
extern const s32 kCarBoneYellow = ARGB(0xFF, 0xFF, 0xFF, 0);
u8 gCarModelUpdateForced;
CarModel* gPlayerCarModel;  // the player's own car

u8 gAnimateCockpit = 1;      // draw the cockpit

extern "C" {

// Default ambient (c0) and diffuse (c1) light colors for car models.
void SetDefaultCarLighting(void) {
    gCarLighting.c0 = 0x00555766;
    gCarLighting.c1 = 0x00FFF5D9;
}

CarTint* GetCarLighting(void) { return &gCarLighting; }

u32* GetCarDiffuseLightColor(void) { return &gCarLighting.c1; }

// Reads a gauge from the car's value file: the needle pivot "x, y" (named name) and up to 8 keys "value x,y". Each key
// gives a reading and a point the needle aims at; the angle is taken from the pivot to that point. Needs 2 keys or
// more.
void ParseGaugeDefinition(Gauge* g, ValueNode* node, s32 model, const char* name, f32 scale, f32 offset,
                          const f32* src) {
    g->src = src;
    if (!node->Has(name)) {
        g->bone = 0;
        return;
    }
    f32 cx = 0.0f;
    f32 cy = 0.0f;
    if (sscanf(node->GetValue(name), "%f, %f", &cx, &cy) != 2) {
        GamePanic("%s: bad format", name);
    }
    g->bone = CreateJoint(model, name, -1);
    g->count = 0;
    for (; g->count < 8; g->count++) {
        char key[32];
        SafeSprintf(key, 32, "%s%d", name, g->count + 1);
        if (!node->Has(key)) {
            break;
        }
        GaugePair* keyframe = &g->pairs[g->count];
        f32 x = 0.0f;
        f32 y = 0.0f;
        if (sscanf(node->GetValue(key), "%f %f,%f", &keyframe->val, &x, &y) != 3) {
            GamePanic("gauge %s: bad format", key);
        }
        keyframe->angle = Atan2F(x - cx, -(y - cy));
        keyframe->val *= scale - offset;
        keyframe->val += offset;
    }
    if (g->count < 2) {
        GamePanic("gauge %s: pair_count < 2", name);
    }
    int last = g->count - 1;
    g->min = g->pairs[0].val;
    g->max = g->pairs[last].val;
}

}  // extern "C"

Gauge::~Gauge(void) {
    if (bone) {
        FreeJoint(bone);
    }
}

extern "C" {

// Draws the needle: clamps the source value to the gauge's range, finds the two keys around it and turns the needle
// by interpolating their angles.
void DrawGauge(Gauge* g, const ValMatrix* f) {
    if (g->bone) {
        f32 lo = g->min;
        f32 hi = g->max;
        f32 v = *g->src;
        v = Clamp(v, lo, hi);
        int i;
        for (i = 0; i < g->count - 2; i++) {
            if (g->pairs[i + 1].val > v) {
                break;
            }
        }
        GaugePair* from_key = &g->pairs[i];
        GaugePair* to_key = &g->pairs[i + 1];
        SetJointRotationZ(g->bone, -(from_key->angle + (to_key->angle - from_key->angle) *
                                                           ((v - from_key->val) / (to_key->val - from_key->val))));
        DrawJointModel(g->bone, f);
    }
}

// Reads two sample points (val1 and val2) and fits straight lines for the slider's y and z position against the source
// value; the position values look converted from inches (the constant is 0.0254). No node means a fixed slider at zero.
void SetupNeedleSliderFromNodes(NeedleSlider* s, ValueNode* node, const char* name, const f32* src, f32 scale,
                                f32 offset) {
    s->src = src;
    ValueNode* slider_node = node->FindChild(name);
    if (slider_node) {
        ValVec3 p0 = slider_node->GetVec3("val1");
        ValVec3 p1 = slider_node->GetVec3("val2");
        p0.x = p0.x * scale - offset;
        p1.x = p1.x * scale - offset;
        p0.y *= In(1.0f);
        p1.y *= In(1.0f);
        p0.z *= In(1.0f);
        p1.z *= In(1.0f);
        s->ky = (p1.y - p0.y) / (p1.x - p0.x);
        s->kz = (p1.z - p0.z) / (p1.x - p0.x);
        s->by = p0.y - s->ky * p0.x;
        s->bz = p0.z - s->kz * p0.x;
    } else {
        s->bz = 0.0f;
        s->kz = 0.0f;
        s->by = 0.0f;
        s->ky = 0.0f;
    }
}

// The slider's y and z for the current source value.
void CalculateSliderPosition(NeedleSlider* s, f32* y, f32* z) {
    *y = s->by + *s->src * s->ky;
    *z = s->bz + *s->src * s->kz;
}

}  // extern "C"

extern "C" {
void LoadCarModelDetails(CarModel* m, const char* name, s32 x, s32 inst, const char* dir);
void CreateCarWheels(CarModel* m, CarDesc* r);
void LoadXrayModelData(CarModel* m, CarDesc* r, const char* name, const char* dir);
void UnloadXrayModel(CarModel* m);
void DrawCarModels(CarModel* m, u32 pass);
}

// Builds the car's models from "<car>.car": waits for the resource set, loads the LODs and details, wheels and xray
// mesh, and takes the driver's color. Car 0 also sets the default lighting. The player's wheel follows the
// draw_player_wheel option.
CarModel::CarModel(CarDesc* r, const CarDef* d) {
    car = 0;
    index = r->index;
    if (index == 0) {
        SetDefaultCarLighting();
    }
    char buf[64];
    SafeStrCopy(buf, d->vehicleName, 64);
    StrNCat(buf, ".car", 64);
    WaitForResourceSet(buf);
    res = GetCarLayout(d->vehicleName);
    InitializeCarInfo(r->index, 0, (CarDef*)d);
    models = drawModels;
    lods = lodTable;
    lodCount = &numLods;
    s32 driver = d->driver;
    s32 inst = driver >= 0 ? r->index : 0;
    char dir[64];
    SafeSprintf(dir, 64, "%s.car", d->vehicleName);
    LoadCarModelDetails(this, d->vehicleName, d->vehicle, inst, dir);
    CreateCarWheels(this, r);
    LoadXrayModelData(this, r, d->vehicleName, dir);
    s32 drv = d->driver;
    gCarModels[index] = this;
    r->lodModel = lodModels[1];
    s32 c = FindDriver(drv)->color;
    color = c;
    r->color = c;
    Bind(&r->kind);
    drawWheel = 1;
    if (r->kind == 'PCAR') {
        SyncOptionBool(1, "draw_player_wheel", &drawWheel);
    }
    if (r->kind == 'PCAR' && GetWorldRaceOpts()->type == kEventCrush) {
        gPlayerCarModel = this;
    }
}

// Unloads everything the constructor loaded.
CarModel::~CarModel(void) {
    UnloadXrayModel(this);
    int i;
    for (i = 0; i < numLods; i++) {
        drawModels[i] = -1;
        mrModelUnload(lodModels[i]);
    }
    for (i = 0; i < numShadows; i++) {
        mrModelUnload(shadows[i].model);
    }
    mrModelUnload(chassis);
    FreeJoint(wheelBone);
    FreeJoint(shiftLight);
    FreeDriverModel(rider);
    for (i = 0; i < 4; i++) {
        DeleteWheelMod(wheels[i]);
        wheels[i] = 0;
    }
    gCarModels[index] = 0;
    delete xraySusp;
    DecrementLayoutReference(res);
    res = 0;
    if (gPlayerCarModel == this) {
        gPlayerCarModel = 0;
    }
}

extern "C" {

int IsCarModelBoosting(CarModel* m) { return m->car->turbo_time_left > FLT_EPSILON; }

// Picks the first LOD whose distance limit is beyond the car's aspect-scaled camera distance, never finer than minLod.
// The car being viewed is limited to LOD 1 at most.
void UpdateCarLodBasedOnDistance(CarModel* m) {
    f32 distance = GetDistanceToCamera(&m->frame.pos);
    distance *= GetViewAspectScale(-1);
    m->curLod = *m->lodCount - 1;
    for (int i = 0; i < *m->lodCount; i++) {
        if (distance < m->lods[i].dist) {
            m->curLod = i;
            break;
        }
    }
    if (m->curLod < m->minLod) {
        m->curLod = m->minLod;
    }
    if (m->curLod >= *m->lodCount) {
        m->curLod = *m->lodCount - 1;
    }
    if (m->index == GetViewCar(-1)) {
        m->curLod = m->curLod > 1 ? 1 : m->curLod;
    }
}

f32 ApplyCarLightScale(CarModel* m) { return SetRenderLightScale(gCarLighting.alpha * m->car->alpha); }

// 1 for a boosting car or the player's model (set only for a 'PCAR' in a Crush event; drawn in the second pass), else
// 0.
int GetCarModelDrawPass(CarModel* m) {
    return IsCarModelBoosting(m) || m == gPlayerCarModel;
}

void DrawCarRider(CarModel* m);
void DrawCarBoneSurfs(CarModel* m);
void DrawCarWheels(CarModel* m);
void DrawViewCarDetails(CarModel* m);
void DrawCarXrayMesh(CarModel* m);

// Draws all cars in one call, from car 0's model: sets each LOD, then lights the cars and draws all other cars' riders,
// then their body surfaces, then their wheels, and the car being viewed last.
void DrawCarModels(CarModel* m, u32 pass) {
    if (m->index != 0) {
        return;
    }
    CarModel** model_slot = gCarModels;
    for (int i = 0; *model_slot && i < kRaceCarSlots; model_slot++, i++) {
        if (pass != GetCarModelDrawPass(*model_slot)) {
            UpdateCarLodBasedOnDistance(*model_slot);
        }
    }
    // Gather all active opponent cars separately so the current view car draws last.
    CarModel* mine = CarAt(GetViewCar(-1));
    CarModel* list[kRaceCarSlots];
    int n = 0;
    model_slot = gCarModels;
    CarModel** draw_slot = list;
    for (int i = 0; *model_slot && i < kRaceCarSlots; model_slot++, i++) {
        if (*model_slot != mine) {
            *draw_slot++ = *model_slot;
            n++;
        }
    }
    gCarLighting.alpha = SetRenderLightScale(1.0f);
    u32 old_ambient = SetRenderAmbientColor(gCarLighting.c0);
    u32 old_light = SetRenderLightColor(gCarLighting.c1);
    // Draw opponent riders, bone surfaces, and wheels in three passes, then draw the view car.
    for (int i = 0; i < n; i++) {
        CarModel* draw_model = list[i];
        u32 t = GetCarModelDrawPass(draw_model);
        if (t != pass) {
            if (t) {
                ApplyStuntFog(draw_model->index);
            }
            DrawCarRider(draw_model);
            if (t) {
                RestoreStuntFog();
            }
        }
    }
    for (int i = 0; i < n; i++) {
        CarModel* draw_model = list[i];
        u32 t = GetCarModelDrawPass(draw_model);
        if (t != pass) {
            if (t) {
                ApplyStuntFog(draw_model->index);
            }
            DrawCarBoneSurfs(draw_model);
            if (t) {
                RestoreStuntFog();
            }
        }
    }
    for (int i = 0; i < n; i++) {
        CarModel* draw_model = list[i];
        u32 t = GetCarModelDrawPass(draw_model);
        if (t != pass) {
            if (t) {
                ApplyStuntFog(draw_model->index);
            }
            DrawCarWheels(draw_model);
            if (t) {
                RestoreStuntFog();
            }
        }
    }
    u32 t = GetCarModelDrawPass(mine);
    if (t != pass) {
        if (t) {
            ApplyStuntFog(mine->index);
        }
        DrawViewCarDetails(mine);
        if (t) {
            RestoreStuntFog();
        }
    }
    SetRenderLightScale(gCarLighting.alpha);
    SetRenderLightColor(old_light);
    SetRenderAmbientColor(old_ambient);
}

// Draws the driver model, shown only when the LOD allows a rider and the car's flag 0x100 is clear.
void DrawCarRider(CarModel* m) {
    if (m->rider) {
        int show = m->lods[m->curLod].rider && !(m->car->raceFlags & 0x100);
        ApplyCarLightScale(m);
        DrawDriverModel(m->rider, m->car, show);
    }
}

// Draws the body: for each body surface group, the dent vectors go in as bone data and each car part is drawn with its
// frame. A mirrored race flips the x axis. Nothing is drawn while the car is blinking off.
void DrawCarBoneSurfs(CarModel* m) {
    ValMatrix f;
    if (m->car->blink < 0.01f) {
        return;
    }
    ApplyCarLightScale(m);
    BoneSurf* bone_surface;
    int mirror = (GetWorldRaceOpts()->flags >> 1) & 1;
    for (int i = 0; i < m->numBoneSurfs; i++) {
        bone_surface = &m->boneSurfs[i];
        u32 mask = m->car->model_flags & bone_surface->mask;
        BoneArg arg;
        arg.a = m->GetColor();
        arg.b = kCarBoneYellow;
        if (FAbs(m->car->damage[0]) <= FLT_EPSILON) {
            MarkBoneMgrDirty();
        }
        s32 h = (s32)mrCreateBoneVectorWordCommand(1, &m->car->dents[bone_surface->first + 1],
                                                   bone_surface->last - bone_surface->first, 1, (const u32*)&arg, 2);
        for (int j = 0; j < m->car->nParts; j++) {
            CarDrawPart* bone_frame = &m->car->parts[j];
            if (bone_frame->mask & mask) {
                if (mirror) {
                    f = bone_frame->frame;
                    ScaleVector(&f.rot.x, f.rot.x, -1.0f);
                    DrawModelMasked(m->models[m->curLod], &f, h, bone_frame->mask);
                } else {
                    DrawModelMasked(m->models[m->curLod], &bone_frame->frame, h, bone_frame->mask);
                }
                mask &= ~bone_frame->mask;
            }
        }
        if (!gSkipLeftoverMaskedDraw) {
            if (mirror) {
                ValMatrix f;
                f = m->scaled;
                ScaleVector(&f.rot.x, f.rot.x, -1.0f);
                DrawModelMasked(m->models[m->curLod], &f, h, mask);
            } else {
                DrawModelMasked(m->models[m->curLod], &m->scaled, h, mask);
            }
        }
    }
    DrawCarXrayMesh(m);
}

// Draws the four spinning wheels.
void DrawCarWheels(CarModel* m) {
    ApplyCarLightScale(m);
    int mine = GetViewCar(-1) == m->index;
    for (int i = 0; i < 4; i++) {
        DrawSpinningWheel(m->wheels[i], m->car->wheels[i].spin, mine);
    }
}

void DrawCarXraySusp(CarModel* m);

// The viewed car: when the camera shows the body, the rider and body (and wheels for LODs without a mirror); when it
// shows the suspension instead, the wheel spin is updated and the xray suspension is drawn.
void DrawViewCarDetails(CarModel* m) {
    if (ViewShowsCarBody(-1)) {
        DrawCarRider(m);
        DrawCarBoneSurfs(m);
        if (m->lods[m->curLod].noMirror) {
            for (int i = 0; i < 4; i++) {
                DrawSpinningWheel(m->wheels[i], m->car->wheels[i].spin, 1);
            }
        }
    } else if (ViewShowsCarSuspension(-1) || gCarModelUpdateForced) {
        ApplyCarLightScale(m);
        for (int i = 0; i < 4; i++) {
            UpdateWheelSpin(m->wheels[i], m->car->wheels[i].spin);
        }
        DrawCarXraySusp(m);
    }
}

// Draws the xray (x-ray style) mesh over the body, for LODs 0 to 2, posing it with the camera-facing vector.
void DrawCarXrayMesh(CarModel* m) {
    if (m->xray != -1 && m->curLod <= 2) {
        CarDrawState* c = m->car;
        ValVec3 v;
        MulVecT(&v, &GetCameraMatrix()->rot.x, &c->pose.rot);
        ValVec3* facing_vector = &m->car->meshPoints[m->facingPos];
        *facing_vector = v;
        facing_vector = &m->car->meshPoints[m->facingNeg];
        ScaleVector(facing_vector, v, -1.0f);
        s32 h = (s32)mrCreateBoneVectorCommand(1, &m->car->meshPoints[1], m->xrayBones);
        if (m->curLod <= 1 && !(m->car->flags & 0x20)) {
            DrawModelMasked(m->xray, &m->scaled, h, m->suspGroup);
        } else {
            DrawModelMasked(m->xray, &m->frame, h, m->xrayMask);
        }
    }
}

}  // extern "C"

void CarModel::Draw(void) {
    DrawCarModels(this, 1);
}

void CarModel::DrawSecondPass(void) {
    DrawCarModels(this, 0);
}

extern "C" void DrawDashboardOverlay(CarModel* m);

// For the car being viewed from the dashboard view, draws the dashboard on top of the scene.
void CarModel::PostDraw(void) {
    if (index == GetViewCar(-1) && ViewShowsDashboard(-1)) {
        gCarLighting.alpha = SetRenderLightScale(car->alpha);
        DrawDashboardOverlay(this);
        SetRenderLightScale(gCarLighting.alpha);
    }
}

// A dashboard corner pairs a colored point with its texture coordinates. Name unproven.
struct DashVtx {
    struct ColoredPoint {
        ValVec3 pos;
        u32 color;
    } point;
    V2 uv;
};

static inline void SetVtx(DashVtx* out, f32 x, f32 y, f32 s, f32 t) {
    DashVtx vtx;
    vtx.point.pos.Set(x, y, 0.0f);
    vtx.point.color = 0xFFFFFFFF;
    vtx.uv.x = s;
    vtx.uv.y = t;
    *out = vtx;
}

extern "C" {

// Moves the frame to where the dashboard sits in the car, by an offset given in the car's own axes.
static inline void OffsetDashboardFrame(ValMatrix& f) {
    ValVec3 w;
    ValVec3 off;
    off.x = -0.3f;
    off.y = 1.1f;
    off.z = 0.12f;
    MulVecM(&w, &off, &f.rot);
    AddVec3(&f.pos, f.pos, w);
}

// Draws the cockpit: the dashboard texture quad, the chassis with pedal and slider positions as bone data (or the
// plain chassis when the cockpit is not animated), the seven gauges, the shift light and the steering wheel
// turned by the steering amount.
void DrawDashboardOverlay(CarModel* m) {
    SetupCameraProjection(0.1f, 20.0f, GetViewFov(-1));
    ClearRenderScreen(2);
    s32 tex = GetDashboardOverlayTexture();
    if (tex != -1) {
        ValMatrix f;
        DashVtx vertices[4] = {};
        SetVtx(&vertices[0], -0.09f, -0.0225f, 0.0f, 0.25f);
        SetVtx(&vertices[1], 0.09f, -0.0225f, 1.0f, 0.25f);
        SetVtx(&vertices[2], 0.09f, 0.0225f, 1.0f, 0.0f);
        SetVtx(&vertices[3], -0.09f, 0.0225f, 0.0f, 0.0f);
        u16 idx[6] = {0, 3, 1, 1, 3, 2};
        f = m->frame;
        OffsetDashboardFrame(f);
        BeginTexturedDrawWithMatrix(tex, &f);
        mrDrawIndexedColorTriangles(vertices, 4, idx, 6);
        EndTexturedDraw();
    }
    if (!gAnimateCockpit) {
        DrawModelMasked(m->chassis, &m->frame, 0, 5);
    } else {
        ValVec3 k;
        ValVec3 bone_vectors[23];
        int i;
        for (i = 0; i < 23; i++) {
            bone_vectors[i].x = 0.0f;
            bone_vectors[i].y = 0.0f;
            bone_vectors[i].z = 0.0f;
        }
        k.x = 0.0f;
        k.y = In(1.0f);
        k.z = In(5.0f);
        f32 s = m->car->drive_throttle;
        ScaleVector(&bone_vectors[1], k, s);
        s = m->car->brake_input;
        ScaleVector(&bone_vectors[2], k, s);
        s = 1.0f - m->car->drive_brake;
        ScaleVector(&bone_vectors[3], k, s);
        bone_vectors[20] = bone_vectors[1];
        bone_vectors[21] = bone_vectors[21];  // the target loads and rewrites both
        bone_vectors[22] = bone_vectors[22];
        CalculateSliderPosition(&m->speedoSlider, &bone_vectors[4].x, &bone_vectors[5].x);
        DrawModelMasked(m->chassis, &m->frame, (u32)mrCreateBoneVectorCommand(1, &bone_vectors[1], 22), 0xFFFFFFFF);
        DrawModelMasked(m->models[1], &m->frame, 0, m->car->model_flags & 0xFFFDFF9F);
    }
    DrawGauge(&m->speedometer, &m->frame);
    DrawGauge(&m->tachometer, &m->frame);
    DrawGauge(&m->oilPressure, &m->frame);
    DrawGauge(&m->oilTemp, &m->frame);
    DrawGauge(&m->waterTemp, &m->frame);
    DrawGauge(&m->fuel, &m->frame);
    DrawGauge(&m->volts, &m->frame);
    if (m->car->flags & 2) {
        DrawJointModel(m->shiftLight, &m->frame);
    }
    if (m->drawWheel) {
        SetJointRotationZ(m->wheelBone, -gWheelTurnScale * m->car->steer_amount);
        DrawJointModel(m->wheelBone, &m->frame);
    }
}

void DrawCarXraySusp(CarModel* m) { DrawXraySusp(m->xraySusp, m->car, m->wheels); }

}  // extern "C"

// Takes the car's pose, scales it by the car's scale, and poses the four wheels.
void CarModel::Set(const AnimSlot* s) {
    f32 k;
    int i;

    AnimObj::Set(car);
    k = ((const CarDrawState*)s)->scale;
    scale = k;
    if (FAbs(k - 1.0f) <= FLT_EPSILON) {
        scaled = frame;
    } else {

        scaled.pos = frame.pos;
        ScaleVector(&scaled.rot.x, frame.rot.x, k);
        ScaleVector(&scaled.rot.y, frame.rot.y, k);
        ScaleVector(&scaled.rot.z, frame.rot.z, k);
    }
    for (i = 0; i < 4; i++) {
        PoseWheelFromState(wheels[i], &car->wheels[i], &frame, scale);
    }
}

// Draws the car's shadow volume from the LOD set by distance (none when too far, or for the viewed car when the view
// hides its shadow). The volume is stretched by how far the car is above the ground and by the light angle.
void CarModel::DrawShadow(void) {
    f32 r = GetViewAspectScale(-1);
    f32 s = Sq(r);
    f32 scale = GetSquaredDistanceToCamera(&frame.pos);
    s = scale * s;
    int i = numShadows - 1;
    while (i >= 0 && s < Sq(shadows[i].dist)) {
        i--;
    }
    if (i < 0 || (index == GetViewCar(-1) && !ViewShowsTargetCarShadow(-1))) {
        return;
    }
    ValVec3 p = frame.pos;
    s16 flags = Flags();
    ValVec3 up;
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    s32 hit = 0;
    f32 k;
    f32 h;
    if (GetGroundAt(&flags, &p, &up, &hit)) {
        f32 d = -PSVECDotProduct(&up, GetLightDirection());
        h = frame.pos.y - p.y;
        k = 1.0f / (MaxF(0.1f, d));
    } else {
        h = 0.0f;
        k = 1.5f;
    }
    DrawModelShadowVolume(shadows[i].model, &scaled, 0xFFFFFFFF, k * (h + shadowRadius));
    for (int j = 0; j < 4; j++) {
        DrawWheelShadowLod(wheels[j], s, h * k);
    }
}

extern "C" {

s32 GetCarSecondLodModel(CarModel* m) { return m->lodModels[1]; }

f32 GetWheelTireRadius(CarModel* m, int wheel_index) { return GetTireRadius(m->wheels[wheel_index]); }

// Loads <name>.car/lod.val and finds its highest numbered detail node (detail5 down to detail1) and loads from the
// table that node's use key names: the LOD
// models (lodN gives a distance limit; a "y" flag means no mirror), the shadow models, the chassis, wheel and shift
// light, the rider, the xray models, and the body surface groups from bone.mvl (or bone.val when that is missing).
void LoadCarModelDetails(CarModel* m, const char* name, s32 x, s32 inst, const char* dir) {
    char path[256];
    SafeSprintf(path, 256, "%s.car/lod.val", name);
    ValueTable* table = LoadValueTable(path);
    ValueNode* node;
    int k = 4;
    do {
        char key[64];
        SafeSprintf(key, 64, "detail%d", k + 1);
        node = table->FindChild(key);
        k--;
    } while (!node && k >= 0);
    if (!node) {
        GamePanic("Can't get detail table for %s", name);
    }
    ValueNode* use = (ValueNode*)table->FindChild(node->GetValue("use"));
    m->minLod = node->GetIntValue("min");
    node->GetFloat("scale");
    m->mirrorLod = node->GetIntValue("mirror");
    if (m->mirrorLod < m->minLod) {
        m->minLod = m->mirrorLod;
    }
    m->numLods = 0;
    char tex[256];
    SafeSprintf(tex, 256, "%s1.tex", name);
    use->GetString("base_tex", tex);
    use->GetString("base_texa", 0);
    char mdl[64];
    SafeSprintf(mdl, 64, "%s/%s", dir, use->GetValue("model"));
    // Parse distance thresholds and mirror flags for each LOD level from lod.val.
    for (;;) {
        char key[64];
        SafeSprintf(key, 64, "lod%d", m->numLods);
        if (!use->Has(key)) {
            break;
        }
        f32 dist = 0.0f;
        char mode[32] = "n";
        if (sscanf(use->GetValue(key), "%f %s", &dist, mode) != 2) {
            GamePanic("Lod table %s: bad value %s", name, use->GetValue(key));
        }
        char* y = strchr(mode, 'y');
        LodEntry* lod_entry = &m->lods[m->numLods];
        lod_entry->dist = dist;
        lod_entry->noMirror = y != 0;
        m->numLods++;
    }
    if (m->mirrorLod >= m->numLods) {
        m->mirrorLod = m->numLods - 1;
    }
    // Load optional shadow-caster models and record their bounding radius.
    if (table->HasChild("shadow")) {
        ValueNode* shadow_node = table->FindChild("shadow");
        const char* shadow_model = shadow_node->GetValue("model");
        int i;
        for (i = 0; i < 16; i++) {
            char key[16];
            SafeSprintf(key, 16, "lod%d", i);
            char model_path[64];
            SafeSprintf(model_path, 64, "%s.car/%s%d.mod", name, shadow_model, i + 1);
            if (!shadow_node->Has(key) || !ResourceExists(model_path)) {
                break;
            }
            m->shadows[i].model = mrModelLoad(model_path, 0, dir);
            m->shadows[i].dist = shadow_node->GetFloat(key);
        }
        m->numShadows = i;
        if (i > 0) {
            ModelInfo* info = GetModelInfo(m->shadows[0].model);
            m->shadowRadius = info->radius + PSVECMag(&info->center);
            RegisterShadowCaster(m);
        } else {
            m->shadowRadius = 0.0f;
        }
    } else {
        m->numShadows = 0;
    }
    FreeValueTable(table);
    char cm[32];
    SafeSprintf(cm, 32, "%sc.mod", mdl);
    if (!ResourceExists(cm)) {
        SafeSprintf(cm, 32, "%s0.mod", mdl);
    }
    // Load all LOD models, chassis/rider/x-ray meshes, then parse bone-surface visibility groups.
    for (int i = 0; i < m->numLods; i++) {
        char model_path[64];
        SafeSprintf(model_path, 64, "%s%d.mod", mdl, i);
        m->lodModels[i] = mrModelLoad(model_path, inst, dir);
        m->drawModels[i] = m->lodModels[i];
        m->lods[i].rider = ModelHasJoint(m->lodModels[i], "neck") || ModelHasJoint(m->lodModels[i], "butt");
        m->lods[i].wheels = ModelHasJoint(m->lodModels[i], "wheel");
    }
    s32 m1 = m->lodModels[1];
    m->chassis = mrModelLoad(cm, inst, dir);
    m->wheelBone = CreateJoint(m->chassis, "wheel", -1);
    m->shiftLight = CreateJoint(m->chassis, "shift_light", -1);
    m->rider = CreateDriverModel(name, m1, inst);
    const char* xm = use->GetString("xray_model", "xray.mod");
    m->xraySusp = new ("xray_model") XraySusp(xm);
    char bone_path[256];
    SafeSprintf(bone_path, 256, "%s.car/bone.mvl", name);
    if (!ResourceExists(bone_path)) {
        SafeSprintf(bone_path, 256, "%s.car/bone.val", name);
    }
    m->numBoneSurfs = 0;
    BoneSurf* bs;
    ValueTable* bone_table = LoadValueTable(bone_path);
    bs = m->boneSurfs;
    u32 all = 0;
    for (int i = 0;; i++) {
        char key[256];
        SafeSprintf(key, 256, "bonesurf_%d", i + 1);
        if (!bone_table->HasChild(key)) {
            break;
        }
        ValueNode* bone_node = bone_table->FindChild(key);
        m->numBoneSurfs = i + 1;
        bs->first = bone_node->GetIntValue("first_bone");
        bs->last = bone_node->GetIntValue("last_bone");
        bs->mask = ParseHexMask(bone_node->GetValue("group_mask"));
        all |= bs->mask;
        bs++;
    }
    m->boneSurfs[0].mask |= ~all & 1;
    if (m->numBoneSurfs == 0) {
        m->numBoneSurfs = 1;
        m->boneSurfs[0].mask = 0xFFFFFFFF;
        m->boneSurfs[0].first = 0;
        m->boneSurfs[0].last = m->res->numBones;
    }
    FreeValueTable(bone_table);
}

void CreateCarWheels(CarModel* m, CarDesc* r) {
    for (int i = 0; i < 4; i++) {
        int front = i == 0 || i == 1;
        const char* cls;
        if (front) {
            cls = m->res->physics->FindChild("Front")->GetValue("wheel_class");
        } else {
            cls = m->res->physics->FindChild("Rear")->GetValue("wheel_class");
        }
        m->wheels[i] = CreateWheelMod(cls, m->index, i);
        r->wheelSize[i] = GetTireRadius(m->wheels[i]);
    }
}

void LoadXrayModelData(CarModel* m, CarDesc* r, const char* name, const char* dir) {
    char values_path[256];
    SafeSprintf(values_path, 256, "%s.car/efxmesh.val", name);
    ValueTable* table = TryLoadValueTable(values_path);
    if (table && table->HasChild("boneset")) {
        ValueNode* node = table->FindChild("boneset");
        char model_path[256];
        SafeSprintf(model_path, 256, "%s.car/%s", name, node->GetValue("model_name"));
        m->xray = mrModelLoad(model_path, 0, dir);
        m->facingPos = node->GetIntValue("facing_pos");
        m->facingNeg = node->GetIntValue("facing_neg");
        m->xrayBones = node->GetIntValue("num_bones");
        if (node->Has("group_mask")) {
            m->suspGroup = ParseHexMask(node->GetValue("group_mask"));
        } else {
            m->suspGroup = 0xFFFFFFFF;
        }
        m->xrayMask = 1 << node->GetIntValue("suspension_group");
        SafeSprintf(r->xrayMesh, 32, "%s.car/%s", name, node->GetValue("mesh_name"));
        FreeValueTable(table);
    } else {
        m->xray = -1;
        m->xrayBones = 0;
        r->xrayMesh[0] = 0;
    }
}

void UnloadXrayModel(CarModel* m) {
    if (m->xray != -1) {
        mrModelUnload(m->xray);
        m->xray = -1;
    }
}

f32 gVoltGaugeValue = 12.3f;  // battery volts

void InitializeDashboardGauges(CarModel* m, u8* data) {
    m->car = (CarDrawState*)(data + m->offset);
    SetCarDrawState(m->index, m->car);
    ValueNode* node = m->res->physics->FindChild("Chassis");
    ParseGaugeDefinition(&m->volts, node, m->chassis, "volt_gauge", 1.0f, 0.0f, &gVoltGaugeValue);
    ParseGaugeDefinition(&m->speedometer, node, m->chassis, "speedometer", Mph(1.0f), Mph(0.0f), &m->car->speedXZ);
    SetupNeedleSliderFromNodes(&m->speedoSlider, node, "speedo_slider", &m->car->speedXZ, Mph(1.0f), Mph(0.0f));
    ParseGaugeDefinition(&m->tachometer, node, m->chassis, "tachometer", 1.0f, 0.0f, &m->car->engine_rpm);
    ParseGaugeDefinition(&m->oilPressure, node, m->chassis, "oil_pressure_gauge", 1.0f, 0.0f, &m->car->oil_pressure);
    ParseGaugeDefinition(&m->oilTemp, node, m->chassis, "oil_temp_gauge", FToK(1.0f), FToK(0.0f), &m->car->oil_temp);
    ParseGaugeDefinition(&m->waterTemp, node, m->chassis, "water_temp_gauge", FToK(1.0f), FToK(0.0f),
                         &m->car->water_temp);
    ParseGaugeDefinition(&m->fuel, node, m->chassis, "fuel_gauge", 1.0f, 0.0f, &m->car->fuel);
}

/* Helper name unproven: unused, so the linker strips its code, while the object keeps its strings in .data */
static void CarTexName(char* buf, const char* name, int i) {
    SafeSprintf(buf, 64, "white.tex");
    SafeSprintf(buf, 64, "%s%2.2d.tga", name, i);
}

void InitAllDashboardGauges(void) {
    u8* data = (u8*)GetPhysMessagePhobs();
    CarModel* m;
    for (int i = 0; (m = CarAt(i)) != 0; i++) {
        InitializeDashboardGauges(m, data);
    }
}

}  // extern "C"

// The player car's draw state ends with the car it looks like. Name unproven.
struct PlayerCarDrawState : CarDrawState {
    s32 carIndex;  // offset 0xFA8
};

PlayerCarModel::PlayerCarModel(CarDesc* r, CarDef* d) : CarModel(r, d) {}

PlayerCarModel::~PlayerCarModel(void) {}

void PlayerCarModel::Set(const AnimSlot* s) {
    CarModel* src = gCarModels[((const PlayerCarDrawState*)s)->carIndex];
    models = src->lodModels;
    lods = src->lodTable;
    lodCount = &src->numLods;
    CarModel::Set(s);
}

int PlayerCarModel::vf28(void) { return 1; }

extern const f32 WheelTurnAngle = 60.0f * 0.017453292f;
