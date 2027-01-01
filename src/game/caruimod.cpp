// The garage and Versus roll call show a rotating view of the selected truck. The unlock screen shows
// the new truck over a reflective floor instead of the selection backdrop.
// The first truck can start loading on the next update. Once the preview holds a truck's files, it waits
// until more than 0.45 seconds after a new request before starting a replacement. Changing the selection
// restarts the wait. Two previews requesting the same truck can share a load.
// When the files are ready the preview builds the body, wheels, shadow and extra moving parts.
// The truck starts in the requested colour. Later paint changes normally blend over a quarter of a second.
// A locked selection appears as a dark silhouette. The Mammoth_E chassis gets sparks and, unless shown
// as a silhouette, a changing fog colour. The first preview updates all sparks once its own truck loads.
// The camera starts circling after half a second of preview updates, even if the truck has yet to appear.
// A turn takes 15 seconds. Changing trucks does not restart the camera.
// The first preview sets up shared effects and the last one to leave releases them.
// Unused: a track scene would place the previews in a small racing world. Menu setup leaves it off.
// Talks to: garage, mroll, widgets, driver, res, model, wheelmod, carsetup, cenvmap, stuntpart, mrender.
#include "game/cenvmap.h"
#include "game/stuntpart.h"
#include "game/trackmod.h"

struct CarSetup;
#include "game/carbody.h"
#include "game/dot.h"
#include <stdio.h>
#include <string.h>
#include "game/common.h"
#include "game/tvtx.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/joint.h"
#include "game/gtime.h"
#include "game/vidsetup.h"
#include "game/mem.h"
#include "game/res.h"
#include "game/ovlayout.h"
#include "game/heightfld.h"
#include "game/gx.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/strfunc.h"
#include "game/moduletag.h"
#include "game/blendpair.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/rvec.h"
#include "game/wheelsetup.h"
#include "game/mtx33.h"
#include "game/menustate.h"
#include "game/gamedb.h"
#include "game/math_types.h"
#include "game/plainvec.h"
#include "macros.h"
#include "game/units.h"
#include <revolution/MTX.h>
#include "game/strcopy.h"
#include <math.h>
#include "game/groundvis.h"
// Stripped by the linker. 2250.0f is the far clip CarUIScreen::Draw passes.
static f32 FarClip(void) { return 2250.0f; }

// Mtx33: mtx33.h.

#include "game/carsetup.h"
#include "game/wheelmod.h"
#include "game/mathutil.h"
#include "game/minworld.h"
#include "game/vecmul.h"
#include "game/ease.h"
#include "game/mat3_inl.h"
#include "game/vec3_inl.h"
#include "game/carmesh.h"
#include "game/asyncresset.h"
#include "game/menucustomview.h"
// The menu state the car view sits in; it only tracks whether it is active.
#include "game/caruimod.h"


// Treats wheels 0 and 1 as the front pair for preview placement, wheel models and shadows.
static inline int IsFront(int i) { return i == 0 || i == 1; }
// CarUIModel::Load and CarUIModel::SetPose treat only wheels 0 and 2 as left.
static inline int IsLeft(int i) {
    int left = 1;
    if (i != 0 && i != 2) {
        left = 0;
    }
    return left;
}

// Odd smoothstep: -2|x|^3 + 3x^2 with the sign of x, for x in [-1, 1].

class CarUIModel {
public:
    const ValVec3& WheelPosition(int index) const;
    CarUIModel(void);
    ~CarUIModel(void);
    void Reset(void);
    void Load(const char* carName);
    void Unload(void);
    void LoadEfx(const char* path);
    void UnloadEfx(void);
    void SetPose(const ValMatrix* f, const f32* wheel_y, const f32* steer);
    void Draw(void);
    void DrawShadow(void);
    void DrawEfx(void);

    u8 loaded;         // offset 0x0
    // Elapsed seconds when the paint fade began.
    f32 start;         // offset 0x4
    // Paint colour the body is fading to.
    s32 anim;          // offset 0x8
    // Source colour for the quarter-second fade. A new choice during a fade starts at the current blended colour.
    s32 animSet;       // offset 0xC
    // Body model handle ("low1.mod"), -1 before a load.
    s32 model;         // offset 0x10
    // Shadow volume model handle ("shadow1.mod"), -1 before a load.
    s32 shadow;        // offset 0x14
    // Front wheel mod, of the "front" wheel_class in physics.val.
    WheelMod* fwheels;    // offset 0x18
    // Rear wheel mod, of the "rear" wheel_class in physics.val.
    WheelMod* rwheels;    // offset 0x1C
    // Memory the front wheel mod is built in, held as long as this object.
    void* fwheelBuf;  // offset 0x20
    // Memory the rear wheel mod is built in, held as long as this object.
    void* rwheelBuf;  // offset 0x24
    // Effect model handle from "efxmesh.val", -1 without one.
    s32 efx;           // offset 0x28
    // Bone that DrawEfx sets to the camera matrix's x axis.
    s32 facingPos;     // offset 0x2C
    // Bone that DrawEfx sets to the negated axis.
    s32 facingNeg;     // offset 0x30
    // "num_bones": bones from index 1 sent with the effect model.
    s32 numBones;      // offset 0x34
    // All 40 US efxmesh.val bonesets omit group_mask, so DrawEfx uses -1 for all groups.
    u32 groupMask;     // offset 0x38
    // US effects load at_rest positions. DrawEfx updates facing bones and, with a mesh, the four wheel points.
    ValVec3 bones[80]; // offset 0x3C
    // Boneset mesh, 0 without one: its wheelPoint bones follow the wheel heights.
    CarMesh* boneset;  // offset 0x3FC
    // Car name given to Load; never read.
    char name[0x20];   // offset 0x400
    // setup.modelOffset, added to the pose in car space.
    ValVec3 offset;        // offset 0x420
    // Wheel rest positions in car space, worked out by Load.
    ValVec3 wheelPos[4];   // offset 0x42C
    // The car's physics values; also given to SetupMinWorldCar.
    CarSetup setup;    // offset 0x45C
    // The right rear wheel's ride height, used by the camera and the floor.
    f32 rideHeight;    // offset 0x594
    // Body's world matrix: the pose given to SetPose plus offset.
    ValMatrix frame;       // offset 0x598
    // Wheel heights given to SetPose.
    f32 wheelY[4];     // offset 0x5C8
    // World matrix of each wheel, built by SetPose.
    ValMatrix wheels[4];   // offset 0x5D8
};

// Sets the light direction for CarUIScreen::Draw from a fixed vector, reversed and normalized.
void SetCarUiLight(void) {
    ValVec3 d;
    ValVec3 v;
    SetVec(&v, 0.0f, 250.0f, -150.0f);
    ScaleVector(&d, v, -1.0f);
    PSVECNormalize(&d, &d);
    SetRenderLightDirection(&d);
}

// Mark the preview empty when first created and after removing a truck. Removing the truck leaves
// the memory for its wheels and the current paint blend in place.
void CarUIModel::Reset(void) {
    loaded = 0;
    shadow = -1;
    model = -1;
    rwheels = 0;
    fwheels = 0;
    name[0] = 0;
    memset(&efx, 0, offsetof(CarUIModel, name) - offsetof(CarUIModel, efx));
    efx = -1;
    frame.Identity();
    for (int i = 0; i < sizeof(wheels) / sizeof(wheels[0]); i++) {
        wheels[i].Identity();
    }
    offset.x = 0.0f;
    offset.y = 0.0f;
    offset.z = 0.0f;
    memset(&setup, 0, sizeof(CarSetup));
    rideHeight = 0.0f;
}

// Initializes the model for CarUIScreen::Init and allocates separate front and rear wheel buffers.
CarUIModel::CarUIModel(void) {
    Reset();
    start = GetElapsedSeconds();
    animSet = 0;
    anim = 0;
    fwheelBuf = MemAlloc("fwheelbuf", GetWheelModSize());
    rwheelBuf = MemAlloc("rwheelbuf", GetWheelModSize());
}

// Frees the front and rear wheel model buffers.
CarUIModel::~CarUIModel(void) {
    MemFreeType1(fwheelBuf);
    MemFreeType1(rwheelBuf);
}

// Build the preview when the truck's files arrive. Load the body (low1.mod) and shadow (shadow1.mod).
// Use the front and rear wheel types in physics.val to choose the wheels and their tyre radii.
// Each axle sits half a wheelbase from the centre. The wheels start half the axle width to either side,
// at tyre radius minus ride height. The unlock camera and floor reflection use the right rear ride height.
// Load the moving details last.
void CarUIModel::Load(const char* carName) {
    char path[0x100];
    char file[0x20];
    SafeSprintf(path, 0x100, "%s.car", carName);
    SafeStrCopy(name, carName, 0x20);
    SafeSprintf(file, 0x20, "%s/low1.mod", path);
    model = mrModelLoad(file, 0, path);
    SafeSprintf(file, 0x20, "%s/shadow1.mod", path);
    shadow = mrModelLoad(file, 0, path);
    SafeSprintf(file, 0x20, "%s/physics.val", path);
    ValueTable* table = LoadValueTable(file);
    fwheels = CreateWheelModIn(table->FindChild("front")->GetValue("wheel_class"), fwheelBuf);
    rwheels = CreateWheelModIn(table->FindChild("rear")->GetValue("wheel_class"), rwheelBuf);
    LoadCarPhysicsValues(&setup, carName);
    int i;
    for (i = 0; i < 4; i++) {
        setup.wheels[i].radius = IsFront(i) ? fwheels->GetTireRadius() : rwheels->GetTireRadius();
    }
    offset = setup.modelOffset;
    f32 wheelbase = setup.wheelbase;
    f32 ftrack = setup.ftrack;
    f32 rtrack = setup.rtrack;
    rideHeight = setup.wheels[3].rideHeight;  // right rear wheel
    FreeValueTable(table);
    for (i = 0; i < 4; i++) {
        int left = IsLeft(i);
        int front = IsFront(i);
        ValVec3 p;
        p.x = 0.5f * (left ? -1.0f : 1.0f) * (front ? ftrack : rtrack);
        p.y = setup.wheels[i].radius - setup.wheels[i].rideHeight;
        p.z = wheelbase * (0.5f * (front ? 1.0f : -1.0f));
        wheelPos[i] = p;
    }
    LoadEfx(path);
    loaded = 1;
}

// Drops the body, shadow, wheels and effects if a truck is present, then resets the empty preview.
void CarUIModel::Unload(void) {
    if (loaded) {
        loaded = 0;
        mrModelUnload(model);
        mrModelUnload(shadow);
        UnloadWheelMod(fwheels);
        UnloadWheelMod(rwheels);
        UnloadEfx();
        Reset();
    }
}

// Add the truck's moving details if they are not already loaded. Without efxmesh.val there
// would be no extra model, bones or mesh. A file missing its bone settings would stop the game.
// Those settings name the model and mesh, choose two bones to face the camera and can limit which
// parts appear. All 40 US files let every part appear. All have a section for bone positions at rest,
// but 18 leave it empty. A missing position defaults to zero. Unused: without that section, the game
// would leave all the positions untouched. The preview ignores the four optional suspension readings.
void CarUIModel::LoadEfx(const char* path) {
    if (efx == -1) {
        ValueNode* node;
        char file[0x100];
        SafeSprintf(file, 0x100, "%s/efxmesh.val", path);
        ValueTable* table = TryLoadValueTable(file);
        if (!table) {
            efx = -1;
            numBones = 0;
            boneset = 0;
            return;
        }
        char bonesetName[0x100] = {0};
        if (table->HasChild("boneset")) {
            node = table->FindChild("boneset");
            sprintf(bonesetName, "%s/%s", path, node->GetValue("mesh_name"));
            char mod[0x100];
            SafeSprintf(mod, 0x100, "%s/%s", path, node->GetValue("model_name"));
            efx = mrModelLoad(mod, 0, path);
            facingPos = node->GetIntValue("facing_pos");
            facingNeg = node->GetIntValue("facing_neg");
            numBones = node->GetIntValue("num_bones");
            if (node->Has("group_mask")) {
                groupMask = ParseHexMask(node->GetValue("group_mask"));
            } else {
                groupMask = -1;
            }
        } else {
            GamePanic("carmodelview: %s has no boneset table", file);
        }
        if (table->HasChild("at_rest")) {
            ValV3 zero(0.0f, 0.0f, 0.0f);
            ValueNode* rest_node = table->FindChild("at_rest");
            for (int i = 0; i < numBones; i++) {
                char key[0x20];
                SafeSprintf(key, 0x20, "%d", i);
                bones[i] = rest_node->GetVec3Or(key, zero);
            }
        } else {
            memset(bones, sizeof(bones), 0);
        }
        const char* susp[4] = {"lf", "rf", "lr", "rr"};
        if (table->HasChild("susp")) {
            ValueNode* s = table->FindChild("susp");
            for (int j = 0; j < 4; j++) {
                s->GetInt(susp[j], -1);
            }
        }
        FreeValueTable(table);
        if (bonesetName[0]) {
            boneset = LoadCarMesh(bonesetName);
        } else {
            boneset = 0;
        }
    }
}

// Unloads the efx model and releases the boneset mesh, each if present (Unload calls it).
void CarUIModel::UnloadEfx(void) {
    if (efx != -1) {
        mrModelUnload(efx);
        efx = -1;
    }
    if (boneset) {
        ReleaseCarMesh(boneset);
        boneset = 0;
    }
}

// Places the body at its offset from the truck's centre. Places each wheel from the same centre,
// then raises it by the supplied travel. Turns the right wheels half a turn to face out and reverses
// their spin. The menu supplies zero spin on both sides.
void CarUIModel::SetPose(const ValMatrix* f, const f32* wheel_y, const f32* steer) {
    ValMatrix w;
    ValVec3 flip_rotation;
    ValVec3 steer_rotation;
    ValVec3 world_offset;
    ValVec3 t;
    frame = *f;
    MulVecM(&world_offset, &offset, &frame.rot);
    AddVec3(&frame.pos, frame.pos, world_offset);
    for (int i = 0; i < 4; i++) {
        wheelY[i] = wheel_y[i];
        int left = IsLeft(i);
        w = *f;
        MulVecM(&t, &wheelPos[i], &w.rot);
        AddVec3(&w.pos, w.pos, t);
        f32 h = wheel_y[i];
        AddScaledVec3(&w.pos, w.pos, w.rot.y, h);
        if (!left) {
            flip_rotation.x = 0.0f;
            flip_rotation.y = M_PI;
            flip_rotation.z = 0.0f;
            TurnEuler(&w.rot, flip_rotation);
        }
        steer_rotation.x = steer[i] * (left ? 1.0f : -1.0f);
        steer_rotation.y = 0.0f;
        steer_rotation.z = 0.0f;
        TurnEuler(&w.rot, steer_rotation);
        wheels[i] = w;
    }
}

// Draws the body with a quarter-second paint blend that starts and ends slowly, then the wheels and effects.
void CarUIModel::Draw(void) {
    ValVec3 tmp[80];
    memset(tmp, 0, sizeof(tmp));
    f32 t = LerpRange(0.0f, 0.25f, 0.0f, 1.0f, GetElapsedSeconds() - start);
    s32 frameNo = LerpPackedColor(animSet, anim, Ease(t));
    s32 mat = (s32)mrCreateBoneVectorWordCommand(1, tmp, 0x50, 1, (const u32*)&frameNo, 1);
    u32 flags;
    SetDefaultCarModelMask(&flags);
    flags |= 0x10000000;
    DrawModelMasked(model, &frame, mat, flags);
    for (int i = 0; i < 4; i++) {
        if (IsFront(i)) {
            fwheels->DrawModel(&wheels[i]);
        } else {
            rwheels->DrawModel(&wheels[i]);
        }
    }
    DrawEfx();
}

// Draws the shadow volumes of the body's shadow model and the four wheels (CarUIScreen::Draw and DrawLights call it).
void CarUIModel::DrawShadow(void) {
    DrawModelShadowVolume(shadow, &frame, -1, 40.0f);
    for (int i = 0; i < 4; i++) {
        if (IsFront(i)) {
            fwheels->DrawShadow(&wheels[i], 40.0f);
        } else {
            rwheels->DrawShadow(&wheels[i], 40.0f);
        }
    }
}

// Draws the effect model if present. Two bones point along the camera's right axis in opposite directions.
// With a mesh, four more points follow wheel travel relative to the body's vertical offset.
void CarUIModel::DrawEfx(void) {
    const ValMatrix* f = &frame;
    if (efx != -1) {
        const ValMatrix* cam = GetCameraMatrix();
        ValVec3 p = cam->rot.x;
        ValVec3* positive_facing = &bones[facingPos];
        *positive_facing = p;
        ValVec3* negative_facing = &bones[facingNeg];
        ScaleVector(negative_facing, p, -1.0f);
        CarMesh* bone_set = boneset;
        if (bone_set) {
            for (int i = 0; i < sizeof(wheelY) / sizeof(wheelY[0]); i++) {
                bones[bone_set->wheelPoint[i]].Set(0.0f, wheelY[i] - offset.y, 0.0f);
            }
        }
        DrawModelMasked(efx, f, (u32)mrCreateBoneVectorCommand(1, &bones[1], numBones), groupMask);
    }
}


// The custom view: the zero-filled copy of its table is the 0x28 bytes after UICustomControl's.

// A named async resource set shared between car views.
struct ResourceLoader {
    // Requests 0x16E360 bytes for a caruimod loader. The asynchronous set rounds the buffer up to 0x16E800.
    ResourceLoader(const char* const name) { set = CreateAsyncResourceSet(0x16E360, name); }
    // Check the load's progress. A truck still loading or ready to use keeps the loader busy.
    // An idle loader or one in an unknown state counts as free.
    int IsIdle(void) { return GetAsyncResourceSetStatus(set) == 0; }
    // Name of the resource set it holds; empty when free.
    char name[0x20];        // offset 0x0
    // The async resource set it loads into.
    AsyncResourceSet* set;  // offset 0x20
    // Reference count shared by matching active loads. The final release finishes the set and clears its name.
    s32 refs;               // offset 0x24
};


struct WheelHit {
    // Wheel prefix (lf, rf, lr, rr); never read.
    const char* name;  // offset 0x0
    // Unused. No US carview.val supplies wheel hit values. This stays zero and has no reader.
    f32 hit;           // offset 0x4
    // Unused. No US carview.val supplies wheel angles. This stays zero and has no reader.
    f32 angle;         // offset 0x8
};

WheelHit gCarUIWheelHits[4] = {{"lf", 0.0f, 0.0f}, {"rf", 0.0f, 0.0f}, {"lr", 0.0f, 0.0f}, {"rr", 0.0f, 0.0f}};

u8 gCarUITrackScene;   // track scene mode
f32 gCarUIFrameTime;  // frame time
f32 gCarUITotalTime;  // total time
s32 gResourceLoaderCount;  // loader count
s32 gCarUIViewCount;  // view count
u8 gCarUIClearWarned;
u8 gCarUIBackgroundWarned;
u8 gCarUIEnvMapWarned;
u8 gCarUIBackbufferWarned;
ResourceLoader* gResourceLoaders[4];
ValVec3 gCarUICameraTarget;  // camera target
CarUIScreen* gCarUIScreens[4];

// Allocates one caruimod resource loader and appends it to the shared loader array.
static inline void CreateLoader(void) {
    ResourceLoader* loader = new ("ResLoader") ResourceLoader("caruimod");
    gResourceLoaders[gResourceLoaderCount] = loader;
    gResourceLoaderCount++;
}

// Removes the idle loader selected by DestroyLoader and shifts later entries down.
static inline void RemoveIdleLoader(ResourceLoader* loader, ResourceLoader** slot, int index) {
    if (loader) {
        DeleteAsyncResourceSet(loader->set);
        delete loader;
    }
    gResourceLoaderCount--;
    memmove(slot, slot + 1, (gResourceLoaderCount - index) * sizeof(*slot));
}


// Deletes the first idle loader in gResourceLoaders with its async set; panics if none is idle (~CarUIScreen calls it).
static inline void DestroyLoader(void) {
    for (int i = 0; i < gResourceLoaderCount; i++) {
        if (gResourceLoaders[i]->IsIdle()) {
            RemoveIdleLoader(gResourceLoaders[i], &gResourceLoaders[i], i);
            return;
        }
    }
    GamePanic("ResourceLoader::DestroyOne - didn't find an idle ResourceLoader - did you forget to call "
              "ResourceLoader::Unload?");
}

// Drops a reference to the loader on name; at zero, finishes its set (unloaded, back to idle) and clears its name.
static inline void ReleaseLoader(const char* name) {
    for (int i = 0; i < gResourceLoaderCount; i++) {
        if (!strcasecmp(gResourceLoaders[i]->name, name)) {
            ResourceLoader* loader = gResourceLoaders[i];
            if (--loader->refs == 0) {
                FinishAsyncResourceSet(loader->set);
                SafeStrCopy(loader->name, "", 0x20);
            }
            return;
        }
    }
}

// Share a truck's files between previews. If a busy loader has the requested name, ignoring case,
// count another user and report success. Otherwise the game expects a free loader and starts the last
// free one with one user. If that fails, clear the name and user count and report failure.
static inline int AcquireLoader(const char* name) {
    ResourceLoader* loader;
    int idle = -1;
    for (int i = 0; i < gResourceLoaderCount; i++) {
        if (gResourceLoaders[i]->IsIdle()) {
            idle = i;
        } else if (!strcasecmp(gResourceLoaders[i]->name, name)) {
            gResourceLoaders[i]->refs++;
            return 1;
        }
    }
    loader = gResourceLoaders[idle];
    SafeStrCopy(loader->name, name, 0x20);
    if (RestartAsyncResourceSet(loader->set, loader->name)) {
        loader->refs = 1;
        return 1;
    }
    DebugPrint("caruimod: failed to load %s (too big?)", loader->name);
    SafeStrCopy(loader->name, "", 0x20);
    loader->refs = 0;
    return 0;
}

// Returns 1 once the loader on name has its set loaded, else 0. An empty name also calls silent DebugPrint.
static inline int LoaderReady(const char* name) {
    if (!name[0]) {
        DebugPrint("ResourceLoader: Checking if unnamed resource is loaded???");
        return 0;
    }
    for (int i = 0; i < gResourceLoaderCount; i++) {
        if (!strcasecmp(gResourceLoaders[i]->name, name)) {
            return GetAsyncResourceSetStatus(gResourceLoaders[i]->set) == 2;
        }
    }
    return 0;
}


// Returns the position from the named joint matrix, assuming the lookup supplied one.
ValVec3 GetFramePosition(s32 model, const char* name) {
    ValMatrix* joint_frame = 0;
    FindJointMatrixByName(model, name, &joint_frame);
    return joint_frame->pos;
}
// The game keeps this diagnostic. The accessor name and invalid-index fallback are unverified.
inline const ValVec3& CarUIModel::WheelPosition(int index) const {
    if ((u32)index >= sizeof(wheelPos) / sizeof(wheelPos[0])) {
        DebugPrint("%d is not a valid wheel index", index);
        return wheelPos[0];
    }
    return wheelPos[index];
}

// Lines the preview up with the backdrop. The rear centre and two front joints set its direction.
// The camera looks above and behind the front midpoint. Until the truck loads, the preview uses
// the camera's target as the truck's centre.
// Once loaded, the front axle sits six inches behind that midpoint, with height set by the right front tyre.
// Wheel travel starts at the body's vertical offset, less eight inches with a backdrop. Without one,
// the unlock preview uses the origin and leaves the axes unturned.
void InitializeCarSlotView(MinWorldSlot* slot_view, s32 model, CarUIModel* ui_model) {
    memset(slot_view, 0, sizeof(MinWorldSlot));
    slot_view->valid = 1;
    if (ui_model->loaded) {
        for (int i = 0; i < 4; i++) {
            slot_view->wheelY[i] = ui_model->setup.modelOffset.y;
            if (model != -1) {
                slot_view->wheelY[i] -= In(8.0f);
            }
        }
    }
    if (model != -1) {
        const ValVec3& front_right = GetFramePosition(model, "front_r");
        const ValVec3& front_left = GetFramePosition(model, "front_l");
        const ValVec3& rear_center = GetFramePosition(model, "rear_c");
        // Aim the preview frame forward from the rear center toward the front-wheel midpoint.
        ValV3 mid(Lerp(front_left.x, front_right.x, 0.5f), Lerp(front_left.y, front_right.y, 0.5f),
                  Lerp(front_left.z, front_right.z, 0.5f));
        SubtractVec3(&slot_view->frame.rot.z, mid, rear_center);
        SubtractVec3(&slot_view->frame.rot.x, front_right, front_left);
        PSVECCrossProduct(&slot_view->frame.rot.z, &slot_view->frame.rot.x, &slot_view->frame.rot.y);
        PSVECCrossProduct(&slot_view->frame.rot.y, &slot_view->frame.rot.z, &slot_view->frame.rot.x);
        PSVECNormalize(&slot_view->frame.rot.x, &slot_view->frame.rot.x);
        PSVECNormalize(&slot_view->frame.rot.y, &slot_view->frame.rot.y);
        PSVECNormalize(&slot_view->frame.rot.z, &slot_view->frame.rot.z);
        AddScaledVec3(&gCarUICameraTarget, mid, slot_view->frame.rot.z, -1.5566f);
        AddScaledVec3(&gCarUICameraTarget, gCarUICameraTarget, slot_view->frame.rot.y, 1.2283f);
        if (ui_model->loaded) {
            f32 rad = ui_model->fwheels->GetTireRadius();
            f32 back;
            const ValVec3& wheel = ui_model->WheelPosition(1);
            f32 h = -slot_view->wheelY[1];
            back = -(In(6.0f) + wheel.z);
            AddScaledVec3(&slot_view->frame.pos, mid, slot_view->frame.rot.z, back);
            f32 zero = 0.0f;
            f32 lift = zero + (h + (-wheel.y + rad));
            AddScaledVec3(&slot_view->frame.pos, slot_view->frame.pos, slot_view->frame.rot.y, lift);
        } else {
            slot_view->frame.pos = gCarUICameraTarget;
        }
    } else {
        slot_view->frame.Identity();
    }
}


// Frames the truck for selection. Fits the smaller angular span of the active position rectangle and
// shifts the view to its centre after correcting for widescreen. Without that rectangle the camera uses
// the default distance and no shift. A view taller than its corrected width triples the tilt.
// The unlock camera instead orbits at the preset distance with a correction for rear ride height.
void CarUIScreen::Camera(int x, int y, int w, int h, f32 yaw, f32 pitch) {
    if (gCarUITrackScene || mode == 0) {
        f32 d = dist;
        f32 offX = 0.0f;
        f32 offY = 0.0f;
        int w2 = (f32)ceil(w / GetWidescreenScale());
        x -= (w2 - w) / 2;
        f32 fx = x;
        f32 fy = y;
        f32 hw = w2 * 0.5f;
        f32 hh = h * 0.5f;
        f32 cx = fx + hw;
        f32 cy = fy + hh;
        f32 proj;
        f32 dummy;
        GetProjectionParams(&proj, &dummy, &dummy, &dummy);
        f32 aspect = (proj * hh) / hw;
        if (aspect > proj) {
            pitch *= 3.0f;
        }
        if (state.active) {
            f32 l = state.x - cx;
            f32 t = state.y - cy;
            f32 r = l + state.w;
            f32 b = t + state.h;
            f32 p = MaxF(0.01f, proj);
            f32 f = hw / p;
            f32 a1 = (f32)AbsD((f32)atan(l / f));
            f32 a2 = (f32)AbsD((f32)atan(r / f));
            f32 ax;
            if (l < 0.0f && r > 0.0f) {
                ax = a1 + a2;
            } else {
                ax = (f32)AbsD(a2 - a1);
            }
            f32 b1 = (f32)AbsD((f32)atan(t / f));
            f32 b2 = (f32)AbsD((f32)atan(b / f));
            f32 ay;
            if (t < 0.0f && b > 0.0f) {
                ay = b1 + b2;
            } else {
                ay = (f32)AbsD(b2 - b1);
            }
            ax = MinF(ax, ay);
            f32 s = sin(0.5f * ax);
            s = MaxF(0.01f, s);
            d = 3.190296f / s;
            f32 mx = 0.5f * (l + r);
            f32 my = 0.5f * (t + b);
            offX = mx * (proj * d) / hw;
            offY = my * (-aspect * d) / hh;
        }
        MinWorldSlot pose;
        if (gCarUITrackScene) {
            GetMinWorldSlot(index, &pose);
        } else {
            InitializeCarSlotView(&pose, bg, model);
        }
        // Selection positions the camera once per update. Unused: the track view would raise the camera
        // in steps until it cleared the ground or used all 400 attempts.
        Mat3 rx;
        for (int i = 0; i < 400; i++) {
            rx.SetRotX(pitch);
            cam.rot.SetRotY(yaw);
            Mat3Mul(&cam.rot, &rx, &cam.rot);
            AddScaledVec3(&cam.pos, gCarUICameraTarget, cam.rot.z, -d);
            // Apply horizontal screen-space offset along the camera right axis.
            AddScaledVec3(&cam.pos, cam.pos, cam.rot.x, -offX);
            f32 clearance;
            f32 ny = -offY;
            AddScaledVec3(&cam.pos, cam.pos, cam.rot.y, ny);
            clearance = 2.0f * aspect;
            if (!gCarUITrackScene) {
                break;
            }
            f32 ground = GetHeightfieldHeight(0, cam.pos.x, cam.pos.z);
            if (ground + clearance < cam.pos.y) {
                break;
            }
            pitch += M_PI / 2.0f / 800.0f;
        }
    } else {
        cam.Identity();
        TurnEuler(&cam.rot, RVec3(0.0f, yaw, 0.0f));
        TurnEuler(&cam.rot, RVec3(pitch, 0.0f, 0.0f));
        f32 rideHeightv = model->rideHeight;
        cam.pos.y -= rideHeightv;
        cam.pos.z -= dist;
        cam.pos.y += camOffset.y;
        cam.pos.x += camOffset.x;
        cam.pos.z += camOffset.z;
        MulVecM(&cam.pos, &cam.pos, &cam.rot);
    }
}

// Start an empty preview with 1.5 seconds on the camera clock. Load the floor tiles even for
// selection, add two shared loaders, create the truck model and open the preview.
void CarUIScreen::Init(const char* view) {
    shine = 0;
    floor_effect_phase = 0.0f;
    nextTint = 0;
    tint = 0;
    pending = 0;
    time = 1.5f;
    cam.Identity();
    slot = -1;
    dist = 6.0f;
    camOffset.x = 0.0f;
    camOffset.y = 0.0f;
    camOffset.z = 0.0f;
    carName[0] = 0;
    loadName[0] = 0;
    loading[0] = 0;
    loaded[0] = 0;
    anim = 0xFF000000;
    if (view) {
        LoadView(view);
    }
    tex = LoadTextureByName("showtile.tex", 0);
    CreateLoader();
    CreateLoader();
    model = new ("CarUISM") CarUIModel;
    Activate();
}

// Unused: a named view in carview.val would set the camera distance and offset and could give
// a contact reading and angle for each wheel. The menu requests no named view and never uses
// those wheel settings. A missing file or view would leave the defaults alone. The US disc has no such file.
void CarUIScreen::LoadView(const char* view) {
    const char* file = "carview.val";
    if (ResourceExists(file)) {
        ValueTable* table = LoadValueTable(file);
        if (table->HasChild(view)) {
            ValueNode* node = table->FindChild(view);
            dist = node->GetFloat("camera_dist", 6.0f);
            camOffset = node->GetVec3Or("camera_offset", ValV3(0.0f, 0.0f, 0.0f));
            ValueNode* w = node->FindChild("wheels");
            if (w) {
                gCarUIWheelHits[0].hit = w->GetFloat("lf_hit", 0.0f);
                gCarUIWheelHits[0].angle = w->GetFloat("lf_angle", 0.0f);
                gCarUIWheelHits[1].hit = w->GetFloat("rf_hit", 0.0f);
                gCarUIWheelHits[1].angle = w->GetFloat("rf_angle", 0.0f);
                gCarUIWheelHits[2].hit = w->GetFloat("lr_hit", 0.0f);
                gCarUIWheelHits[2].angle = w->GetFloat("lr_angle", 0.0f);
                gCarUIWheelHits[3].hit = w->GetFloat("rr_hit", 0.0f);
                gCarUIWheelHits[3].angle = w->GetFloat("rr_angle", 0.0f);
            }
        } else {
            DebugPrint("CarUIModel: Can't find Val table %s in Val file %s!!!", view, file);
        }
        FreeValueTable(table);
    } else {
        DebugPrint("CarUIModel: Can't load Valfile %s!!!!", file);
    }
}

// Prepares reflections, wheels and sparks for the first preview after waiting for the shared files.
// Unlocks use shwenv.tex for reflections. Selection uses cenvmap.tex. Both leave the track scene off.
void LoadCarUIResources(int environment_maps) {
    WaitForResourceSet("hobbyset.res");
    WaitForResourceSet("part.res");
    WaitForResourceSet("race.res");
    WaitForAsyncResourceSet("swlmap.tex");
    LoadEnvironmentMaps(environment_maps != 0);
    InitWheelMods();
    gCarUITrackScene = 0;
    InitUIStuntEmitters();
}

// Release the spark emitters, wheels and reflection maps when the last preview closes. Clear
// the texture substitutions. Unused: the track view would also close the ground and miniature world.
void FreeCarUIAssets(void) {
    if (gCarUITrackScene) {
        ShutdownGroundVis();
        ShutdownMinWorld();
    }
    FreeUIStuntEmitters();
    FreeWheelMods();
    FreeEnvMaps();
    ClearTextureRemaps();
}

// Stores the requested mode and initializes the screen without loading a named view.
CarUIScreen::CarUIScreen(int m) {
    mode = m;
    Init(0);
}

// Closes the selection, roll call or unlock preview. Releases its model and floor texture and removes
// two idle loaders from the shared pool. They need not be the two this preview created.
CarUIScreen::~CarUIScreen(void) {
    Deactivate();
    delete model;
    gxForgetTexture(tex);
    DestroyLoader();
    DestroyLoader();
}

// Unloads any current preview model as the unlock screen starts a fresh reveal.
void CarUIScreen::UnloadModel(void) { model->Unload(); }

// The unlock screen waits for a loaded model and starts the reveal only if it has not already done so.
int CarUIScreen::ModelLoaded(void) { return model->loaded; }

// Sets the preview's target color. A fresh load or a zero previous color skips the usual quarter-second fade.
void CarUIScreen::SetAnim(u32 a) { anim = a; }

// Enables or disables sparks and coloured fog. A silhouette hides that fog on the truck but keeps the sparks.
void CarUIScreen::SetShine(u8 a) { shine = a; }

// Ask for a truck by name and give up this preview's share of any unfinished load. If the preview
// holds a truck's files, wait more than 0.45 seconds from the latest request. Otherwise loading
// can start on the next update. Removing just the model for an unlock leaves the old files in use.
void CarUIScreen::Load(const char* name) {
    if (loading[0]) {
        ReleaseLoader(loading);
        loading[0] = 0;
    }
    SafeStrCopy(carName, name, 0x20);
    pending = 1;
    if (loaded[0]) {
        requestTime = GetElapsedSeconds();
    } else {
        requestTime = -10000.0f;
    }
}

// Runs but does nothing: opening the model window keeps the preview already prepared for the menu.
void CarUIScreen::Reset(void) {}

// Runs but does nothing: closing the model window leaves cleanup until the menu releases the preview.
void CarUIScreen::Close(void) {}

// Registers the preview and sets the starting camera angles. The first preview prepares shared resources.
// Selection loads cc_back.mod. Unlocks have no backdrop. The unused track view would load the sky instead.
void CarUIScreen::Activate(void) {
    if (gCarUIViewCount == 0) {
        LoadCarUIResources(mode);
    }
    if (gCarUITrackScene) {
        CreateMinWorldCar();
        UpdateMinWorld(0.02f);
        bg = mrModelLoad("sky.mod", 0, 0);
    } else {
        bg = -1;
        if (mode == 0) {
            bg = mrModelLoad("cc_back.mod", 0, 0);
        }
    }
    index = gCarUIViewCount;
    gCarUIViewCount++;
    gCarUIScreens[index] = this;
    pitch = 0.197f;
    yaw = 2.452f;
    unkA4 = 0.059f;
}

// Releases the truck, backdrop and both current and incoming loads. Clears their names. The unused track
// view would also release its miniature world. The last preview frees the shared effects.
void CarUIScreen::Deactivate(void) {
    model->Unload();
    if (loaded[0]) {
        ReleaseLoader(loaded);
    }
    if (loading[0]) {
        ReleaseLoader(loading);
    }
    if (gCarUITrackScene) {
        ReleaseMinWorld();
    }
    if (bg != -1) {
        mrModelUnload(bg);
        bg = -1;
    }
    loaded[0] = 0;
    loading[0] = 0;
    loadName[0] = 0;
    carName[0] = 0;
    if (--gCarUIViewCount == 0) {
        FreeCarUIAssets();
    }
}


// Updates the preview in its window, even in the background. Starts the first load on the next update after a request.
// While holding files, waits more than 0.45 seconds from the latest request. A failed start drops the
// request. A later update swaps in the ready truck with the chosen paint, silhouette and shine settings.
// With no change of truck pending or underway, a new paint choice blends from the current colour over
// a quarter of a second. If the previous paint colour was set to zero, the new colour appears at once.
// The first preview advances shared time and, once its model loads, sends sparks from all shining previews.
// After half a second of updates the camera turns once every 15 seconds, even while waiting for a truck.
// Unused: taking a screenshot would pause the preview clock. Load delays and paint use elapsed time separately.
void CarUIScreen::Update(int x, int y, int w, int h, f32 dt) {
    gCarUIFrameTime = dt;
    if (IsTakingScreenshot()) {
        dt = 0.0f;
        gCarUIFrameTime = dt;
    }
    if (index == 0) {
        gCarUITotalTime += dt;
    }
    if (gCarUITrackScene && index == 0) {
        UpdateMinWorld(dt);
    }
    int ready = pending && GetElapsedSeconds() - requestTime > 0.45f;
    if (ready && !loading[0]) {
        pending = 0;
        SafeSprintf(loading, 0x20, "%s.car", carName);
        SafeStrCopy(loadName, carName, 0x20);
        if (!AcquireLoader(loading)) {
            DebugPrint("caruimod: load failed (%s)", loading);
            loading[0] = 0;
        }
    } else if (loading[0] && LoaderReady(loading)) {
        if (loaded[0]) {
            model->Unload();
            ReleaseLoader(loaded);
        }
        model->Load(loadName);
        SetShine((FindVehicleNamed(loadName, 0)->flags >> 2) & 1);
        if (gCarUITrackScene) {
            SetupMinWorldCar(index, &model->setup);
        }
        SafeStrCopy(loaded, loading, 0x20);
        loading[0] = 0;
        CarUIModel* nm = model;
        loadName[0] = 0;
        nm->animSet = nm->anim = anim;
        tint = nextTint;
    }
    if (!loading[0]) {
        CarUIModel* m = model;
        if (m->loaded && !pending) {
            u32 want = anim;
            if (m->anim != want) {
                if (m->anim != 0) {
                    f32 t = LerpRange(0.0f, 0.25f, 0.0f, 1.0f, GetElapsedSeconds() - m->start);
                    m->animSet = LerpPackedColor(m->animSet, m->anim, Ease(t));
                } else {
                    m->animSet = want;
                }
                m->anim = want;
                m->start = GetElapsedSeconds();
            }
        }
    }
    time = time + dt;
    if (!model->loaded) {
        if (time > 2.0f) {
            yaw = yaw + (2.0f * M_PI / 15.0f) * dt;
            pitch = Lerp(pitch, 0.197f, 0.02f);
        }
        Camera(x, y, w, h, yaw, pitch);
    } else {
        f32 box[6];
        GetModelBox(model->model, box);
        GetModelRadius(model->model);
        // Runs but does nothing: the game measures the diagonal of the box around the truck and discards the result.
        sqrt(Sq(box[1] - box[0]) + Sq(box[3] - box[2]) + Sq(box[5] - box[4]));
        sqrt(2.0);
        if (index == 0) {
            SetMenuParticleTimeStep(gCarUITotalTime);
            for (int i = 0; i < gCarUIViewCount; i++) {
                if (gCarUIScreens[i]->shine) {
                    ValVec3 off;
                    off.x = 0.0f;
                    off.y = 0.0f;
                    off.z = 0.0f;
                    if (mode == 0) {
                        MinWorldSlot p;
                        if (gCarUITrackScene) {
                            GetMinWorldSlot(i, &p);
                        } else {
                            InitializeCarSlotView(&p, bg, model);
                            ScaleVector(&p.vel, p.frame.rot.z, -Mph(30.0f));
                        }
                        off = p.vel;
                    }
                    EmitUIStuntSpin(&gCarUIScreens[i]->model->frame, &off, 1.0f, 2.5f, 1.0f);
                }
            }
            UpdateMenuParticles();
        }
        f32 nearZ, farZ;  // unused: the camera's projection is read and dropped
        f32 tanHalf, sinHalf;
        GetProjectionParams(&tanHalf, &nearZ, &farZ, &sinHalf);
        if (time > 2.0f) {
            yaw = yaw + (2.0f * M_PI / 15.0f) * dt;
            pitch = Lerp(pitch, 0.197f, 0.02f);
        }
        Camera(x, y, w, h, yaw, pitch);
    }
}

// Prepare reflections before drawing the truck. Use the truck's centre for selection and the origin
// for an unlock. Redraw the shared reflection on alternate calls, leaving out nearby objects.
// Ask to clear the whole screen to transparent black and clear its depth too.
void CarUIScreen::PreDraw(void) {
    ValVec3 t;
    t.x = 0.0f;
    t.y = 0.0f;
    t.z = 0.0f;
    if (mode == 0) {
        MinWorldSlot p;
        if (gCarUITrackScene) {
            GetMinWorldSlot(index, &p);
        } else {
            InitializeCarSlotView(&p, bg, model);
        }
        t = p.frame.pos;
    }
    UpdateEnvMaps(&cam, &t, 0);
    if (!gCarUIClearWarned) {
        gCarUIClearWarned = 1;
        DebugPrint("%s", "GC: CarUIModel is clearing screen");
    }
    if (!gCarUIBackgroundWarned) {
        gCarUIBackgroundWarned = 1;
        DebugPrint("%s", "GC: because this screen has no background right now");
    }
    if (!gCarUIEnvMapWarned) {
        gCarUIEnvMapWarned = 1;
        DebugPrint("%s", "GC: and the GC envmap stomps the backbuffer");
    }
    if (!gCarUIBackbufferWarned) {
        gCarUIBackbufferWarned = 1;
        DebugPrint("%s", "GC: so no one is actually clearing the backbuffer besides me");
    }
    SetRenderClearColor(0);
    SetRenderViewport(0, 0, gScreenWidth, gScreenHeight);
    ClearRenderScreen(-1);
}



// Casts the unlock truck's shadow in four directions relative to the camera heading, ignoring tilt.
// Uses straight up, then (0.7, -0.7, 0), (0, -0.7, 0.7) and (-0.7, -0.7, 0).
// All four shadow passes start and finish even while waiting for the model. Only a loaded truck casts shadows.
void CarUIScreen::DrawLights(void) {
    Vec dirs[3] = {{0.7f, -0.7f, 0.0f}, {0.0f, -0.7f, 0.7f}, {-0.7f, -0.7f, 0.0f}};
    ValMatrix f;
    ValVec3 l;
    ValVec3 up;
    ValVec3 z;
    ValVec3 y;
    ValVec3 x;
    for (int i = 0; i < sizeof(dirs) / sizeof(dirs[0]) + 1; i++) {
        f = *GetCameraMatrix();
        f.rot.y.y = 1.0f;
        f.rot.x.y = 0.0f;
        f.rot.z.y = 0.0f;
        SetVec(&x, f.rot.x.x, 0.0f, f.rot.x.z);
        SetVec(&z, f.rot.z.x, 0.0f, f.rot.z.z);
        PSVECCrossProduct(&z, &x, &y);
        PSVECNormalize(&x, &x);
        PSVECNormalize(&y, &y);
        PSVECCrossProduct(&x, &y, &z);
        f.rot.x = x;
        f.rot.y = y;
        f.rot.z = z;
        const Vec* d;
        if (i > 0) {
            d = &dirs[i - 1];
        } else {
            up.x = 0.0f;
            up.y = 1.0f;
            up.z = 0.0f;
            d = &up;
        }
        MulVecM(&l, d, &f.rot);
        SetRenderLightDirection(&l);
        if (BeginShadowAlphaDraw(0x14000000)) {
            if (model->loaded) {
                model->DrawShadow();
            }
            EndShadowAlphaDraw();
        }
    }
}

// Sets a floor point's position and colour and scales its horizontal coordinates by 1.333 for the tile pattern.
static inline void SetFloorVertex(TVtx* dst, f32 x, f32 y, f32 z, u32 color) {
    dst->pos.x = x;
    dst->pos.y = y;
    dst->pos.z = z;
    dst->u = 1.333f * x;
    dst->v = 1.333f * z;
    dst->color = color;
}
// Makes the unlock floor reflective. Starts with white and uses a vertically mirrored camera to draw
// the loaded truck. A shining truck also reflects its coloured fog and sparks. Restores the camera
// and overlays translucent white. The 150-segment disc of showtile.tex sits at the bottom of the left
// front tyre, or at height zero while loading. The pattern fades to transparent over the outer half.
void CarUIScreen::DrawFloor(f32 a, u32 color) {
    FillScreen(-1);
    ValMatrix saved = *GetCameraMatrix();
    ValMatrix f = saved;
    f.pos.y *= -1.0f;
    CarUIModel* m = model;
    if (m->loaded) {
        f32 ride = m->rideHeight;
        f32 rad = m->fwheels->GetTireRadius();
        f.pos.y = f.pos.y + (m->wheels[0].pos.y + (m->frame.pos.y - ride) - rad - 0.03f);
    }
    f.rot.x.y *= -1.0f;
    f.rot.y.y *= -1.0f;
    f.rot.z.y *= -1.0f;
    SetRenderCamera(&f);
    if (model->loaded) {
        if (shine) {
            SetStuntFog(a, color);
        }
        model->Draw();
        if (shine) {
            RestoreUIStuntFog();
            DrawMenuParticles();
        }
    }
    SetRenderCamera(&saved);
    FillScreen(0x40FFFFFF);
    m = model;
    f32 y;
    if (m->loaded) {
        y = m->wheels[0].pos.y - m->fwheels->GetTireRadius();
    } else {
        y = 0.0f;
    }
    // Keep the centre alpha out to half the radius and fade only between the two rings
    TVtx vertices[301];
    u16 idx[150 * 9];
    vertices[0].pos.y = y;
    vertices[0].pos.x = 0.0f;
    vertices[0].pos.z = 0.0f;
    vertices[0].u = 0.0f;
    vertices[0].v = 0.0f;
    vertices[0].color = 0x20FFFFFF;
    f32 step = 2.0f * M_PI / 150.0f;
    int i;
    for (i = 0; i < 150; i++) {
        f32 fi = i;
        f32 c = 1.333f * (f32)cos(fi * step);
        f32 s = 1.333f * (f32)sin(fi * step);
        SetFloorVertex(&vertices[1 + i * 2], 2.5f * c, y, 2.5f * s, 0x20FFFFFF);
        SetFloorVertex(&vertices[2 + i * 2], 5.0f * c, y, 5.0f * s, 0x00FFFFFF);
    }
    u16* triangle_indices;
    for (i = 0; i < 150; i++) {
        triangle_indices = &idx[i * 9];
        triangle_indices[0] = 0;
        triangle_indices[1] = i * 2 + 1;
        triangle_indices[2] = i * 2 + 3;
        triangle_indices[3] = i * 2 + 1;
        triangle_indices[4] = i * 2 + 2;
        triangle_indices[5] = i * 2 + 3;
        triangle_indices[6] = i * 2 + 3;
        triangle_indices[7] = i * 2 + 2;
        triangle_indices[8] = i * 2 + 4;
        for (int k = 0; k < 9; k++) {
            if (triangle_indices[k] > 300) {
                triangle_indices[k] -= 300;
            }
        }
    }
    BeginTexturedDrawWorld(tex);
    mrDrawIndexedColorTriangles(vertices, 301, idx, 1350);
    EndTexturedDraw();
}

struct ColorState {
    // Fog colour saved while the tinted silhouette is drawn.
    u32 color;  // offset 0x0
    // Fog range saved with it: the first of GetFogRange's three values (a, b, c).
    f32 a;      // offset 0x4
    // Second of those values, the fog end: saved and put back after the tinted draw.
    f32 b;      // offset 0x8
    // Third value, the fog range-mode depth (0 turns range mode off): saved and put back with a and b.
    f32 c;      // offset 0xC
    // Not an alpha: the fog on/off state that SetFogEnabled(1) returned, restored after the tinted draw.
    u8 alpha;   // offset 0x10
};

// Draws the selection or unlock preview and restores the previous camera. Sets the lighting and poses
// the loaded truck. Selection draws the backdrop behind the truck and uses one shadow pass. Unlocks use
// brighter ambient light, draw the reflective floor first and use four shadow directions.
// Black fog makes a locked truck a silhouette and takes priority over the changing fog on a shining truck.
// Restores the fog before drawing the foreground of the backdrop, then draws sparks if shine is on.
void CarUIScreen::Draw(void) {
    ValMatrix saved;
    saved = *GetCameraMatrix();
    MinWorldSlot p;
    // The menu positions the truck using the backdrop or puts it at the origin. Unused: the track view
    // would use the miniature world's truck position and keep each wheel at least twelve inches down.
    if (gCarUITrackScene) {
        GetMinWorldSlot(index, &p);
        for (int i = 0; i < 4; i++) {
            p.wheelY[i] = MinF(p.wheelY[i], -In(12.0f));
        }
    } else {
        InitializeCarSlotView(&p, bg, model);
    }
    SetupCameraProjection(1.0f, 2250.0f, GetCameraFovAngle());
    SetRenderCamera(&cam);
    SetCarUiLight();
    SetRenderLightScale(1.0f);
    if (mode == 1) {
        SetRenderAmbientColor(0xAAAAC8);
    } else {
        SetRenderAmbientColor(0x555766);
    }
    SetRenderLightColor(0xFFF5D9);
    ValMatrix billboard;
    CalculateBillboardFrame(&billboard);
    mrSetBillboardBoneVectors(&billboard);
    f32 refl;
    u32 reflColor;
    UpdateMenuStuntFloorEffect(&floor_effect_phase, &refl, &reflColor, gCarUIFrameTime);
    if (model->loaded) {
        model->SetPose(&p.frame, p.wheelY, &p.spin.x);
    }
    // Unused: the track view would draw sky and terrain. Unlocks draw the floor without a backdrop.
    if (mode == 1) {
        DrawFloor(refl, reflColor);
    }
    if (bg != -1) {
        ValMatrix id;
        id.Identity();
        if (gCarUITrackScene) {
            id.pos = cam.pos;
            DrawWholeModel(bg, &id);
        } else {
            DrawModelMasked(bg, &id, 0, 1);
        }
    }
    if (gCarUITrackScene) {
        BuildVisibleGround(&cam);
        DrawUIGround();
    }
    if (mode == 0 && BeginShadowAlphaDraw(0x50000000)) {
        if (model->loaded) {
            model->DrawShadow();
        }
        EndShadowAlphaDraw();
    }
    if (mode == 1) {
        DrawLights();
    }
    // Apply optional silhouette tint or stunt fog, draw the truck, foreground layer 2, and particles.
    ColorState st;
    if (tint) {
        st.alpha = SetFogEnabled(1);
        st.color = SetFogColor(0xFF000000);
        GetFogRange(&st.a, &st.b, &st.c);
        StoreAndSetFogRange(1.0f, 1.01f, 1.0f);
    } else {
        memset(&st, 0, sizeof(st));
    }
    if (shine && !tint) {
        SetStuntFog(refl, reflColor);
    }
    if (model->loaded) {
        model->Draw();
    }
    if (shine && !tint) {
        RestoreUIStuntFog();
    }
    if (tint) {
        SetFogColor(st.color);
        StoreAndSetFogRange(st.a, st.b, st.c);
        SetFogEnabled(st.alpha);
    }
    if (bg != -1) {
        ValMatrix id;
        id.Identity();
        DrawModelMasked(bg, &id, 0, 2);
    }
    if (shine) {
        DrawMenuParticles();
    }
    SetRenderCamera(&saved);
}

// Declines every key offered to the model widget so the window can try other controls.
int CarUIScreen::HandleKey(void) { return 0; }

// Lets the selection camera frame the truck inside the position control's rectangle.
void CarUIState::Enter(void) { active = 1; }

// Stops the camera from using the position control's bounds when the window closes.
void CarUIState::Exit(void) { active = 0; }

// Runs but does nothing: this rectangle guides the camera. A separate part of the window draws the truck.
void CarUIState::Draw(void) {}
