// Draws the trucks in a race from the positions, wheel angles and dents supplied by physics.
// 1. Load each truck's body shapes, four wheels and separate shadow models. As the camera
//    moves farther away, switch to simpler shapes at the distances in the truck's lod.val,
//    adjusted for the view. Keep the truck the camera follows at the closest detail used in play.
// 2. The first truck draws the field in two passes. The second draws invincible trucks.
//    In Crush it also draws the player's truck. Each pass scans up to eight trucks, stopping at
//    the first gap, and handles the truck the camera follows last if it belongs in that pass.
// 3. Draw the other trucks' bodies, then their attached wheels. Draw the followed truck's
//    body and wheels together if its camera shows the body. Moving panels use their own
//    positions. Dents bend the body, and a second model shows the suspension up close.
// Runs but does nothing: the driver draw. The model checked for each truck lacks
//    both joints that could supply a driver figure.
// Unused: a blink would hide the body and flexible parts, but the blink switch stays off.
//    The game selects neither the cockpit view nor the suspension view. The cockpit would
//    lack working gauges. The suspension view would show wheels and suspension without the body.
// Talks to: world, animobj, carbody, wheelmod, drivmod, model, mrender and stuntpart.
#include "game/shadowvol.h"
#include "game/bonemgr.h"
#include "game/raceopts.h"
#include "game/stuntpart.h"
#include "game/phystask.h"
#include "game/carinfo.h"
#include "game/vec3_inl.h"
#include "game/drivmod.h"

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
#include "game/stub6.h"

struct Joint;

// The car lighting colours (two packed colours) and the saved light scale.
struct CarTint {
    // Ambient light colour set while CarModel::DrawModels draws the cars.
    u32 c0;               // offset 0x0
    // Diffuse light colour for the car models, also handed out by GetCarDiffuseLightColor.
    u32 c1;               // offset 0x4
    // Light scale in force before car drawing changed it; restored afterwards.
    f32 savedLightScale;  // offset 0x8
};

struct BoneArg {
    // First of the two extra words sent with the bone command: the car's colour.
    s32 a;
    // Second extra word: yellow (kCarBoneYellow).
    s32 b;
};


CarModel* gCarModels[kRaceCarSlots];
CarTint gCarLighting;

extern const f32 WheelTurnAngle;
extern const f32 gWheelTurnScale = WheelTurnAngle;
extern const s32 kCarBoneYellow = ARGB(0xFF, 0xFF, 0xFF, 0);
u8 gCarModelUpdateForced;
CarModel* gPlayerCarModel;  // the player's own car

u8 gAnimateCockpit = 1;      // draw the cockpit

// Default ambient (c0) and diffuse (c1) light colors for car models.
void SetDefaultCarLighting(void) {
    gCarLighting.c0 = 0x00555766;
    gCarLighting.c1 = 0x00FFF5D9;
}

// Unused LOD debug key 11 asks for the shared car lighting record and discards the pointer.
CarTint* GetCarLighting(void) { return &gCarLighting; }

// Unused debug key 4 takes the address of the cars' diffuse light color without changing it.
u32* GetCarDiffuseLightColor(void) { return &gCarLighting.c1; }

// Reads a gauge from the car's value file: the needle pivot "x, y" (named name) and up to 8 keys "value x,y". Each key
// gives a reading and a point the needle aims at; the angle is taken from the pivot to that point. Needs 2 keys or
// more.
void Gauge::ParseDefinition(ValueNode* node, s32 model, const char* name, f32 scale, f32 offset, const f32* source) {
    src = source;
    if (!node->Has(name)) {
        bone = 0;
        return;
    }
    f32 cx = 0.0f;
    f32 cy = 0.0f;
    if (sscanf(node->GetValue(name), "%f, %f", &cx, &cy) != 2) {
        GamePanic("%s: bad format", name);
    }
    bone = CreateJoint(model, name, -1);
    count = 0;
    for (; count < 8; count++) {
        char key[32];
        SafeSprintf(key, 32, "%s%d", name, count + 1);
        if (!node->Has(key)) {
            break;
        }
        GaugePair* keyframe = &pairs[count];
        f32 x = 0.0f;
        f32 y = 0.0f;
        if (sscanf(node->GetValue(key), "%f %f,%f", &keyframe->val, &x, &y) != 3) {
            GamePanic("gauge %s: bad format", key);
        }
        keyframe->angle = Atan2F(x - cx, -(y - cy));
        keyframe->val *= scale - offset;
        keyframe->val += offset;
    }
    if (count < 2) {
        GamePanic("gauge %s: pair_count < 2", name);
    }
    int last = count - 1;
    min = pairs[0].val;
    max = pairs[last].val;
}

// Frees the gauge joint if one was created.
Gauge::~Gauge(void) {
    if (bone) {
        FreeJoint(bone);
    }
}

// Draws the needle: clamps the source value to the gauge's range, finds the two keys around it and turns the needle
// by interpolating their angles.
void Gauge::Draw(const ValMatrix* f) {
    if (bone) {
        f32 lo = min;
        f32 hi = max;
        f32 v = *src;
        v = Clamp(v, lo, hi);
        int i;
        for (i = 0; i < count - 2; i++) {
            if (pairs[i + 1].val > v) {
                break;
            }
        }
        GaugePair* from_key = &pairs[i];
        GaugePair* to_key = &pairs[i + 1];
        SetJointRotationZ(bone, -(from_key->angle + (to_key->angle - from_key->angle) *
                                                           ((v - from_key->val) / (to_key->val - from_key->val))));
        DrawJointModel(bone, f);
    }
}

// Reads two sample points (val1 and val2) and fits straight lines for the slider's y and z position against the source
// value; the positions are given in inches. No node means a fixed slider at zero.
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

// Unused: the game never shows the cockpit dashboard. Its speedometer slider would turn the truck's horizontal
// speed into two numbers and use each as a sideways offset for its own part of the cockpit. Both would be zero
// because no US truck defines the slider.
void CalculateSliderPosition(NeedleSlider* s, f32* y, f32* z) {
    *y = s->by + *s->src * s->ky;
    *z = s->bz + *s->src * s->kz;
}

// Waits for the car's resource set and builds its LODs, details and wheels. With a boneset,
// loads the effects model and records the mesh name for CarBody. Takes the driver's color.
// Car 0 sets the default lighting. The player's steering wheel follows draw_player_wheel.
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
    LoadDetails(d->vehicleName, d->vehicle, inst, dir);
    CreateWheels(r);
    LoadEfxMesh(r, d->vehicleName, dir);
    gCarModels[index] = this;
    r->lodModel = lodModels[1];
    color = FindDriver(d->driver)->color;
    r->color = color;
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
    UnloadEfxMesh();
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

// True while the truck's invincibility timer is running. Ordinary boost alone does not set it.
int CarModel::IsBoosting(void) { return car->turbo_time_left > FLT_EPSILON; }

// Pick the first LOD whose limit exceeds the scaled distance, then apply minLod and the last available index.
// The view car's final index is capped at 1 even if minLod is higher.
void CarModel::UpdateLodBasedOnDistance(void) {
    f32 distance = GetDistanceToCamera(&frame.pos);
    distance *= GetViewAspectScale(-1);
    curLod = *lodCount - 1;
    for (int i = 0; i < *lodCount; i++) {
        if (distance < lods[i].dist) {
            curLod = i;
            break;
        }
    }
    if (curLod < minLod) {
        curLod = minLod;
    }
    if (curLod >= *lodCount) {
        curLod = *lodCount - 1;
    }
    if (index == GetViewCar(-1)) {
        curLod = curLod > 1 ? 1 : curLod;
    }
}

// Sets the saved light scale times this car's factor. The draw calls ignore the previous scale returned here.
f32 CarModel::ApplyLightScale(void) { return SetRenderLightScale(gCarLighting.savedLightScale * car->light_scale); }

// Return 1 (the second draw pass) while the truck is invincible or for the player's truck in
// a Crush event. Return 0 (the first pass) otherwise.
int CarModel::GetDrawPass(void) {
    return IsBoosting() || this == gPlayerCarModel;
}


// Car 0 updates LODs and draws only models outside skip_pass. It draws the other cars' riders, body surfaces
// and wheels in separate loops, then handles the view car under the same pass test.
void CarModel::DrawModels(u32 skip_pass) {
    if (index != 0) {
        return;
    }
    CarModel** model_slot = gCarModels;
    for (int i = 0; *model_slot && i < kRaceCarSlots; model_slot++, i++) {
        if (skip_pass != (*model_slot)->GetDrawPass()) {
            (*model_slot)->UpdateLodBasedOnDistance();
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
    gCarLighting.savedLightScale = SetRenderLightScale(1.0f);
    u32 old_ambient = SetRenderAmbientColor(gCarLighting.c0);
    u32 old_light = SetRenderLightColor(gCarLighting.c1);
    // Check for drivers, draw bodies, then wheels. Handle the followed truck last.
    for (int i = 0; i < n; i++) {
        CarModel* draw_model = list[i];
        u32 t = draw_model->GetDrawPass();
        if (t != skip_pass) {
            if (t) {
                ApplyStuntFog(draw_model->index);
            }
            draw_model->DrawRider();
            if (t) {
                RestoreStuntFog();
            }
        }
    }
    for (int i = 0; i < n; i++) {
        CarModel* draw_model = list[i];
        u32 t = draw_model->GetDrawPass();
        if (t != skip_pass) {
            if (t) {
                ApplyStuntFog(draw_model->index);
            }
            draw_model->DrawBoneSurfs();
            if (t) {
                RestoreStuntFog();
            }
        }
    }
    for (int i = 0; i < n; i++) {
        CarModel* draw_model = list[i];
        u32 t = draw_model->GetDrawPass();
        if (t != skip_pass) {
            if (t) {
                ApplyStuntFog(draw_model->index);
            }
            draw_model->DrawWheels();
            if (t) {
                RestoreStuntFog();
            }
        }
    }
    u32 t = mine->GetDrawPass();
    if (t != skip_pass) {
        if (t) {
            ApplyStuntFog(mine->index);
        }
        mine->DrawViewDetails();
        if (t) {
            RestoreStuntFog();
        }
    }
    SetRenderLightScale(gCarLighting.savedLightScale);
    SetRenderLightColor(old_light);
    SetRenderAmbientColor(old_ambient);
}

// Runs but does nothing: no low1.mod has a "butt" or "neck" joint, so there is no driver
// figure. Drawing one would also require either joint at the current detail and a driver
// who is not marked as hidden.
void CarModel::DrawRider(void) {
    if (rider) {
        int show = lods[curLod].rider && !(car->raceFlags & 0x100);
        ApplyLightScale();
        DrawDriverModel(rider, car, show);
    }
}

// Bend each body group using its dents. Draw moving parts in their own positions.
// Mirror races reverse the x axis. The unused blink would skip this whole draw.
void CarModel::DrawBoneSurfs(void) {
    ValMatrix f;
    if (car->blink < 0.01f) {
        return;
    }
    ApplyLightScale();
    BoneSurf* bone_surface;
    int mirror = (GetWorldRaceOpts()->flags >> 1) & 1;
    for (int i = 0; i < numBoneSurfs; i++) {
        bone_surface = &boneSurfs[i];
        u32 mask = car->model_flags & bone_surface->mask;
        BoneArg arg;
        arg.a = GetColor();
        arg.b = kCarBoneYellow;
        if (FAbs(car->damage[0]) <= FLT_EPSILON) {
            MarkBoneMgrDirty();
        }
        s32 h = (s32)mrCreateBoneVectorWordCommand(1, &car->dents[bone_surface->first + 1],
                                                   bone_surface->last - bone_surface->first, 1, (const u32*)&arg, 2);
        for (int j = 0; j < car->nParts; j++) {
            CarDrawPart* bone_frame = &car->parts[j];
            if (bone_frame->mask & mask) {
                if (mirror) {
                    f = bone_frame->frame;
                    ScaleVector(&f.rot.x, f.rot.x, -1.0f);
                    DrawModelMasked(models[curLod], &f, h, bone_frame->mask);
                } else {
                    DrawModelMasked(models[curLod], &bone_frame->frame, h, bone_frame->mask);
                }
                mask &= ~bone_frame->mask;
            }
        }
        if (!gSkipLeftoverMaskedDraw) {
            if (mirror) {
                ValMatrix f;
                f = scaled;
                ScaleVector(&f.rot.x, f.rot.x, -1.0f);
                DrawModelMasked(models[curLod], &f, h, mask);
            } else {
                DrawModelMasked(models[curLod], &scaled, h, mask);
            }
        }
    }
    DrawEfxMesh();
}

// Draws the four spinning wheels.
void CarModel::DrawWheels(void) {
    ApplyLightScale();
    int mine = GetViewCar(-1) == index;
    for (int i = 0; i < 4; i++) {
        wheels[i]->DrawSpinning(car->wheels[i].angle, mine);
    }
}

// The viewed car: when the camera shows the body, the rider and body (and wheels for LODs without a mirror); when it
// shows the suspension instead, the wheels are drawn at LOD 0 and the xray suspension is drawn.
void CarModel::DrawViewDetails(void) {
    if (ViewShowsCarBody(-1)) {
        DrawRider();
        DrawBoneSurfs();
        if (lods[curLod].noMirror) {
            for (int i = 0; i < 4; i++) {
                wheels[i]->DrawSpinning(car->wheels[i].angle, 1);
            }
        }
    } else if (ViewShowsCarSuspension(-1) || gCarModelUpdateForced) {
        ApplyLightScale();
        for (int i = 0; i < 4; i++) {
            wheels[i]->DrawLod0(car->wheels[i].angle);
        }
        DrawXraySusp();
    }
}

// Draws the efx mesh (the flapping parts, from efxmesh.val) over the body, for LODs 0 to 2, posing it with the
// camera-facing vector.
void CarModel::DrawEfxMesh(void) {
    if (efxModel != -1 && curLod <= 2) {
        CarDrawState* c = car;
        ValVec3 v;
        MulVecT(&v, &GetCameraMatrix()->rot.x, &c->pose.rot);
        ValVec3* facing_vector = &car->meshPoints[facingPos];
        *facing_vector = v;
        facing_vector = &car->meshPoints[facingNeg];
        ScaleVector(facing_vector, v, -1.0f);
        s32 h = (s32)mrCreateBoneVectorCommand(1, &car->meshPoints[1], numEfxBones);
        if (curLod <= 1 && !(car->flags & 0x20)) {
            DrawModelMasked(efxModel, &scaled, h, groupMask);
        } else {
            DrawModelMasked(efxModel, &frame, h, suspGroupMask);
        }
    }
}

// Requests the shared model draw with pass 1 skipped. Only model index zero runs the draw loop.
void CarModel::Draw(void) {
    DrawModels(1);
}

// Requests the shared model draw with pass 0 skipped. Only model index zero runs the draw loop.
void CarModel::DrawSecondPass(void) {
    DrawModels(0);
}

// Runs but does nothing: the followed truck would draw the instruments over the scene
// in dashboard view, which the game never selects.
void CarModel::PostDraw(void) {
    if (index == GetViewCar(-1) && ViewShowsDashboard(-1)) {
        gCarLighting.savedLightScale = SetRenderLightScale(car->light_scale);
        DrawDashboardOverlay();
        SetRenderLightScale(gCarLighting.savedLightScale);
    }
}

// A dashboard corner pairs a colored point with its texture coordinates.
struct DashVtx {
    struct ColoredPoint {
        ValVec3 pos;
        // Unused. SetVtx would use opaque white, but GetDashboardOverlayTexture always returns -1 and skips the quad.
        u32 color;
    } point;
    V2 uv;
};

// Builds a white vertex at Z zero with the supplied texture coordinates for DrawDashboardOverlay.
static inline void SetVtx(DashVtx* out, f32 x, f32 y, f32 s, f32 t) {
    DashVtx vtx;
    vtx.point.pos.Set(x, y, 0.0f);
    vtx.point.color = 0xFFFFFFFF;
    vtx.uv.x = s;
    vtx.uv.y = t;
    *out = vtx;
}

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
void CarModel::DrawDashboardOverlay(void) {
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
        f = frame;
        OffsetDashboardFrame(f);
        BeginTexturedDrawWithMatrix(tex, &f);
        mrDrawIndexedColorTriangles(vertices, 4, idx, 6);
        EndTexturedDraw();
    }
    if (!gAnimateCockpit) {
        DrawModelMasked(chassis, &frame, 0, 5);
    } else {
        ValVec3 k;
        ValVec3 bone_vectors[23];
        int i;
        for (i = 0; i < 23; i++) {
            bone_vectors[i].x = 0.0f;
            bone_vectors[i].y = 0.0f;
            bone_vectors[i].z = 0.0f;
        }
        // Scale the same offset by throttle, brake and one minus clutch. Bone 20 repeats the throttle offset.
        k.x = 0.0f;
        k.y = In(1.0f);
        k.z = In(5.0f);
        f32 s = car->drive_throttle;
        ScaleVector(&bone_vectors[1], k, s);
        s = car->brake_input;
        ScaleVector(&bone_vectors[2], k, s);
        s = 1.0f - car->drive_clutch;
        ScaleVector(&bone_vectors[3], k, s);
        bone_vectors[20] = bone_vectors[1];
        bone_vectors[21] = bone_vectors[21];  // no-op self-copies, kept on purpose
        bone_vectors[22] = bone_vectors[22];
        CalculateSliderPosition(&speedoSlider, &bone_vectors[4].x, &bone_vectors[5].x);
        DrawModelMasked(chassis, &frame, (u32)mrCreateBoneVectorCommand(1, &bone_vectors[1], 22), 0xFFFFFFFF);
        DrawModelMasked(models[1], &frame, 0, car->model_flags & 0xFFFDFF9F);
    }
    speedometer.Draw(&frame);
    tachometer.Draw(&frame);
    oilPressure.Draw(&frame);
    oilTemp.Draw(&frame);
    waterTemp.Draw(&frame);
    fuel.Draw(&frame);
    volts.Draw(&frame);
    if (car->flags & 2) {
        DrawJointModel(shiftLight, &frame);
    }
    if (drawWheel) {
        SetJointRotationZ(wheelBone, -gWheelTurnScale * car->steer_amount);
        DrawJointModel(wheelBone, &frame);
    }
}

// Unused suspension draw. No shipped camera selects the suspension flag and the forced update stays off.
void CarModel::DrawXraySusp(void) { xraySusp->Draw(car, wheels); }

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
        wheels[i]->PoseFromState(&car->wheels[i], &frame, scale);
    }
}

// Draws the car's shadow volume with the last shadow LOD whose start distance the car has passed (none when the car
// is nearer than the first one's, and none for the viewed car when the view hides its shadow). The volume is
// stretched by how far the car is above the ground and by the light angle.
void CarModel::DrawShadow(void) {
    f32 r = GetViewAspectScale(-1);
    f32 s = Sq(r);
    f32 dist_sq = GetSquaredDistanceToCamera(&frame.pos);
    s = dist_sq * s;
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
        wheels[j]->DrawShadowLod(s, h * k);
    }
}

// Effects use the second model for loading, joints, bounds and body splashes regardless of the current draw level.
s32 CarModel::GetSecondLodModel(void) { return lodModels[1]; }

// Supplies the selected wheel class's tire radius for the car effects update.
f32 CarModel::GetWheelTireRadius(int wheel_index) { return wheels[wheel_index]->GetTireRadius(); }

// Read <name>.car/lod.val, trying detail5 down to detail1. The first match sets the detail
// limits and names the body table with "use". Each lodN gives a distance and a "y" there
// allows spinning wheels when the camera shows the followed truck's body. The shadow models
// have a separate table. Load the chassis, find its steering wheel and shift light, try to
// build a driver from the second body model and set up the X-ray suspension. Read the groups
// of body parts that dent together from bone.mvl, falling back to bone.val.
void CarModel::LoadDetails(const char* name, s32 x, s32 inst, const char* dir) {
    char path[256];
    SafeSprintf(path, 256, "%s.car/lod.val", name);  // 256 bytes including NUL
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
    ValueNode* use = table->FindChild(node->GetValue("use"));
    minLod = node->GetIntValue("min");
    node->GetFloat("scale");
    mirrorLod = node->GetIntValue("mirror");
    if (mirrorLod < minLod) {
        minLod = mirrorLod;
    }
    numLods = 0;
    char tex[256];
    SafeSprintf(tex, 256, "%s1.tex", name);
    use->GetString("base_tex", tex);
    use->GetString("base_texa", 0);
    char mdl[64];
    SafeSprintf(mdl, 64, "%s/%s", dir, use->GetValue("model"));
    // Parse distance thresholds and mirror flags for each LOD level from lod.val.
    for (;;) {
        char key[64];
        SafeSprintf(key, 64, "lod%d", numLods);
        if (!use->Has(key)) {
            break;
        }
        f32 dist = 0.0f;
        char mode[32] = "n";
        if (sscanf(use->GetValue(key), "%f %s", &dist, mode) != 2) {
            GamePanic("Lod table %s: bad value %s", name, use->GetValue(key));
        }
        char* y = strchr(mode, 'y');
        LodEntry* lod_entry = &lods[numLods];
        lod_entry->dist = dist;
        lod_entry->noMirror = y != 0;
        numLods++;
    }
    if (mirrorLod >= numLods) {
        mirrorLod = numLods - 1;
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
            shadows[i].model = mrModelLoad(model_path, 0, dir);
            shadows[i].dist = shadow_node->GetFloat(key);
        }
        numShadows = i;
        if (i > 0) {
            ModelInfo* info = GetModelInfo(shadows[0].model);
            shadowRadius = info->radius + PSVECMag(&info->center);
            RegisterShadowCaster(this);
        } else {
            shadowRadius = 0.0f;
        }
    } else {
        numShadows = 0;
    }
    FreeValueTable(table);
    char cm[32];
    SafeSprintf(cm, 32, "%sc.mod", mdl);
    if (!ResourceExists(cm)) {
        SafeSprintf(cm, 32, "%s0.mod", mdl);
    }
    // Load all LOD models, chassis/rider/x-ray meshes, then parse bone-surface visibility groups.
    for (int i = 0; i < numLods; i++) {
        char model_path[64];
        SafeSprintf(model_path, 64, "%s%d.mod", mdl, i);
        lodModels[i] = mrModelLoad(model_path, inst, dir);
        drawModels[i] = lodModels[i];
        lods[i].rider = ModelHasJoint(lodModels[i], "neck") || ModelHasJoint(lodModels[i], "butt");
        lods[i].wheels = ModelHasJoint(lodModels[i], "wheel");
    }
    s32 m1 = lodModels[1];
    chassis = mrModelLoad(cm, inst, dir);
    wheelBone = CreateJoint(chassis, "wheel", -1);
    shiftLight = CreateJoint(chassis, "shift_light", -1);
    rider = CreateDriverModel(name, m1, inst);
    const char* xm = use->GetString("xray_model", "xray.mod");
    xraySusp = new ("xray_model") XraySusp(xm);
    // The first surface gets bit 0 if free. With no bonesurf entries, a single surface covers every bit.
    char bone_path[256];
    SafeSprintf(bone_path, 256, "%s.car/bone.mvl", name);
    if (!ResourceExists(bone_path)) {
        SafeSprintf(bone_path, 256, "%s.car/bone.val", name);
    }
    numBoneSurfs = 0;
    BoneSurf* bs;
    ValueTable* bone_table = LoadValueTable(bone_path);
    bs = boneSurfs;
    u32 all = 0;
    for (int i = 0;; i++) {
        char key[256];
        SafeSprintf(key, 256, "bonesurf_%d", i + 1);
        if (!bone_table->HasChild(key)) {
            break;
        }
        ValueNode* bone_node = bone_table->FindChild(key);
        numBoneSurfs = i + 1;
        bs->first = bone_node->GetIntValue("first_bone");
        bs->last = bone_node->GetIntValue("last_bone");
        bs->mask = ParseHexMask(bone_node->GetValue("group_mask"));
        all |= bs->mask;
        bs++;
    }
    boneSurfs[0].mask |= ~all & 1;
    if (numBoneSurfs == 0) {
        numBoneSurfs = 1;
        boneSurfs[0].mask = 0xFFFFFFFF;
        boneSurfs[0].first = 0;
        boneSurfs[0].last = res->numBones;
    }
    FreeValueTable(bone_table);
}

// Creates the four wheel mods from the "Front" (wheels 0, 1) or "Rear" wheel_class; their radii go in r->wheelSize.
void CarModel::CreateWheels(CarDesc* r) {
    for (int i = 0; i < 4; i++) {
        int front = i == 0 || i == 1;
        const char* cls;
        if (front) {
            cls = res->physics->FindChild("Front")->GetValue("wheel_class");
        } else {
            cls = res->physics->FindChild("Rear")->GetValue("wheel_class");
        }
        wheels[i] = CreateWheelMod(cls, index, i);
        r->wheelSize[i] = wheels[i]->GetTireRadius();
    }
}

// Reads the "boneset" node of "<name>.car/efxmesh.val" into the model (the efx model, facing, bone and suspension
// values) and r->efxMesh; without it, efxModel is -1, numEfxBones 0 and efxMesh empty.
void CarModel::LoadEfxMesh(CarDesc* r, const char* name, const char* dir) {
    char values_path[256];
    SafeSprintf(values_path, 256, "%s.car/efxmesh.val", name);
    ValueTable* table = TryLoadValueTable(values_path);
    if (table && table->HasChild("boneset")) {
        ValueNode* node = table->FindChild("boneset");
        char model_path[256];
        SafeSprintf(model_path, 256, "%s.car/%s", name, node->GetValue("model_name"));
        efxModel = mrModelLoad(model_path, 0, dir);
        facingPos = node->GetIntValue("facing_pos");
        facingNeg = node->GetIntValue("facing_neg");
        numEfxBones = node->GetIntValue("num_bones");
        if (node->Has("group_mask")) {
            groupMask = ParseHexMask(node->GetValue("group_mask"));
        } else {
            groupMask = 0xFFFFFFFF;
        }
        suspGroupMask = 1 << node->GetIntValue("suspension_group");
        SafeSprintf(r->efxMesh, 32, "%s.car/%s", name, node->GetValue("mesh_name"));
        FreeValueTable(table);
    } else {
        efxModel = -1;
        numEfxBones = 0;
        r->efxMesh[0] = 0;
    }
}

// Unloads efxModel via mrModelUnload and sets it to -1 when not already -1.
void CarModel::UnloadEfxMesh(void) {
    if (efxModel != -1) {
        mrModelUnload(efxModel);
        efxModel = -1;
    }
}

f32 gVoltGaugeValue = 12.3f;  // battery volts

// Points car (and the car's CarInfo draw) at offset in data, then reads the dashboard gauges from "Chassis".
void CarModel::InitializeDashboardGauges(u8* data) {
    car = (CarDrawState*)(data + offset);
    SetCarDrawState(index, car);
    ValueNode* node = res->physics->FindChild("Chassis");
    volts.ParseDefinition(node, chassis, "volt_gauge", 1.0f, 0.0f, &gVoltGaugeValue);
    speedometer.ParseDefinition(node, chassis, "speedometer", Mph(1.0f), Mph(0.0f), &car->speedXZ);
    SetupNeedleSliderFromNodes(&speedoSlider, node, "speedo_slider", &car->speedXZ, Mph(1.0f), Mph(0.0f));
    tachometer.ParseDefinition(node, chassis, "tachometer", 1.0f, 0.0f, &car->engine_rpm);
    oilPressure.ParseDefinition(node, chassis, "oil_pressure_gauge", 1.0f, 0.0f, &car->oil_pressure);
    oilTemp.ParseDefinition(node, chassis, "oil_temp_gauge", FToK(1.0f), FToK(0.0f), &car->oil_temp);
    waterTemp.ParseDefinition(node, chassis, "water_temp_gauge", FToK(1.0f), FToK(0.0f),
                         &car->water_temp);
    fuel.ParseDefinition(node, chassis, "fuel_gauge", 1.0f, 0.0f, &car->fuel);
}

/* Unused, so the linker strips its code, while the object keeps its strings in .data */
static void CarTexName(char* buf, const char* name, int i) {
    SafeSprintf(buf, 64, "white.tex");
    SafeSprintf(buf, 64, "%s%2.2d.tga", name, i);
}

// WorldBeginCommon initializes the dashboard gauges from physics messages,
// stopping at the first empty car slot or the slot limit.
void InitAllDashboardGauges(void) {
    u8* data = (u8*)GetPhysMessagePhobs();
    CarModel* m;
    for (int i = 0; (m = CarAt(i)) != 0; i++) {
        m->InitializeDashboardGauges(data);
    }
}

// The player car's draw state ends with the car it looks like.
struct PlayerCarDrawState : CarDrawState {
    // Unused. The ghost model would borrow LOD data by car slot, but its type is absent from the car type map.
    s32 carIndex;  // offset 0xFA8
};

// The ghost car: world.cpp's CreateRaceCars makes a PlayerCarModel ("GhostCarObject") for a type 'S' def, but such
// a def panics first, so it is never built.
PlayerCarModel::PlayerCarModel(CarDesc* r, CarDef* d) : CarModel(r, d) {}

// Unused ghost model destructor. Adds no cleanup to the base car model's teardown.
PlayerCarModel::~PlayerCarModel(void) {}

// AnimObj::Update uses the slot's car index to pick the LOD models, table
// and count pointer before calling CarModel::Set.
void PlayerCarModel::Set(const AnimSlot* s) {
    CarModel* src = gCarModels[((const PlayerCarDrawState*)s)->carIndex];
    models = src->lodModels;
    lods = src->lodTable;
    lodCount = &src->numLods;
    CarModel::Set(s);
}

// Unused virtual slot returning one. The game never constructs a ghost car to receive the call.
int PlayerCarModel::vf28(void) { return 1; }

extern const f32 WheelTurnAngle = 60.0f * (M_PI / 180.0f);
